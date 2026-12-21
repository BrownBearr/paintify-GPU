#include "jobs.h"
#include "gfx.h"
#include "image_io.h"
#include "media.h"

#include <stb_image_write.h>

#include <GLFW/glfw3.h>

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <set>

namespace jobs {
namespace {

// Renders one already-uploaded source frame and waits for it, so the readback
// and the stats are this frame's rather than the previous one's.
void renderOne(Pipeline& pipe, TuningParams& params, const RenderConfig& cfg,
               bool temporal) {
    pipe.render(params, cfg, temporal);
    params.frame += 1.f;
    glFinish();
    pipe.refreshStats();
}

bool report(const ProgressFn& fn, const Progress& p) {
    return fn ? fn(p) : true;
}

// A file that could not be used still counts as handled, so the progress
// reaches its total instead of stopping at 10/13.
bool reportSkip(const ProgressFn& fn, const Result& r, size_t total, double totalMs,
                const std::string& item) {
    Progress p;
    p.done = r.done + r.skipped;
    p.total = int64_t(total);
    p.msPerFrame = r.done ? totalMs / double(r.done) : 0.0;
    p.item = item;
    p.skipped = true;
    return report(fn, p);
}

// True when `out` names the same file as `in` (both must exist to compare).
bool sameFile(const std::string& in, const std::string& out) {
    std::error_code ec;
    return std::filesystem::exists(out, ec) && std::filesystem::equivalent(in, out, ec) && !ec;
}

// stb_image_write's own file writers ignore what fwrite and fclose return,
// so a full disk produced a truncated image and a "wrote" message. Writing
// through a callback into our own FILE lets every step be checked.
struct FileSink {
    FILE* f = nullptr;
    bool ok = true;
    int err = 0;
};

void sinkWrite(void* ctx, void* data, int size) {
    FileSink* s = static_cast<FileSink*>(ctx);
    if (!s->ok || size <= 0) return;
    if (std::fwrite(data, 1, size_t(size), s->f) != size_t(size)) {
        s->ok = false;
        s->err = errno;
    }
}

} // namespace

bool writeImage(const std::string& path, const std::vector<unsigned char>& px,
                int w, int h, const std::string& format) {
    if (px.size() < size_t(w) * size_t(h) * 4) return false;
    FileSink s;
    s.f = imageio::openFile(path, "wb");
    if (!s.f) {
        fprintf(stderr, "failed to write %s (%s)\n", path.c_str(), std::strerror(errno));
        return false;
    }
    int ok = 0;
    if (format == "jpg" || format == "jpeg")
        ok = stbi_write_jpg_to_func(sinkWrite, &s, w, h, 4, px.data(), 92);
    else if (format == "bmp")
        ok = stbi_write_bmp_to_func(sinkWrite, &s, w, h, 4, px.data());
    else if (format == "tga")
        ok = stbi_write_tga_to_func(sinkWrite, &s, w, h, 4, px.data());
    else
        ok = stbi_write_png_to_func(sinkWrite, &s, w, h, 4, px.data(), w * 4);
    // Buffered data only meets the disk here, so this is where "disk full"
    // usually shows up.
    if (std::fflush(s.f) != 0 && s.ok) { s.ok = false; s.err = errno; }
    if (std::fclose(s.f) != 0 && s.ok) { s.ok = false; s.err = errno; }
    if (!ok || !s.ok) {
        // Leave no truncated image behind that looks like a finished one.
        // Regular files only: the path may be a device or a pipe.
        std::error_code ec;
        if (std::filesystem::is_regular_file(path, ec)) std::filesystem::remove(path, ec);
        fprintf(stderr, "failed to write %s%s%s%s\n", path.c_str(),
                s.err ? " (" : "", s.err ? std::strerror(s.err) : "", s.err ? ")" : "");
        return false;
    }
    return true;
}

Result runVideo(Pipeline& pipe, TuningParams params, const RenderConfig& cfg,
                const VideoSpec& spec, const ProgressFn& onProgress) {
    Result r;
    const double t0 = glfwGetTime();

    std::string missing;
    if (!media::haveFfmpeg(&missing)) {
        r.error = missing + " is not on PATH; video needs ffmpeg and ffprobe.";
        return r;
    }

    media::VideoInfo info;
    if (!media::probe(spec.input, &info, &r.error)) return r;

    // ffmpeg -y would truncate the source while the reader still decodes it.
    if (sameFile(spec.input, spec.output)) {
        r.error = "the output would overwrite the source video; choose another file";
        return r;
    }

    // Frames are resampled to the output rate on the way in, so --fps is a
    // real rate conversion and a variable-rate clip stays in sync with its
    // audio (the writer stamps frame n at n / fps).
    const double fps = (spec.fps > 0.0) ? spec.fps : info.fps;
    const int64_t expected = info.duration > 0.0 ? int64_t(info.duration * fps + 0.5)
                                                 : info.frames;

    media::Reader reader;
    if (!reader.open(spec.input, info.width, info.height, fps, 0.0, &r.error)) return r;

    media::EncodeOptions enc;
    enc.fps = fps;
    enc.crf = spec.crf;
    enc.codec = spec.codec;
    enc.preset = spec.preset;
    if (spec.keepAudio && info.hasAudio) {
        enc.audioFrom = spec.input;
        enc.audioCodec = info.audioCodec;
    }

    media::Writer writer;
    if (!writer.open(spec.output, info.width, info.height, enc, &r.error)) return r;

    // Temporal coherence reuses the previous frame's paint where the source
    // did not move. Only meaningful with a threshold set.
    const bool temporal = params.frameDiffThreshold > 0.f;

    pipe.resetTemporal();
    std::vector<unsigned char> frame;
    double totalMs = 0.0;

    while (reader.read(frame)) {
        gfx::WorkScope scope;
        pipe.setSource(frame.data(), info.width, info.height);
        renderOne(pipe, params, cfg, temporal);

        if (!writer.write(pipe.readCanvas())) {
            r.error = "ffmpeg stopped accepting frames";
            break;
        }
        totalMs += pipe.msTotal();
        ++r.done;

        Progress p;
        p.done = r.done;
        // The count is an estimate (duration x rate). Past it, report an
        // unknown total rather than 105% and a negative time left.
        p.total = expected >= r.done ? expected : 0;
        p.msPerFrame = totalMs / double(r.done);
        p.drawn = pipe.lastDrawnCount();
        p.width = info.width;
        p.height = info.height;
        if (!report(onProgress, p)) { r.cancelled = true; break; }
    }

    reader.close();
    // Always close the writer, even on cancel: ffmpeg still has to finalise
    // the container or the file is unplayable.
    const bool encoded = writer.close();

    r.wallSeconds = glfwGetTime() - t0;
    r.gpuMsMean = r.done ? totalMs / double(r.done) : 0.0;
    if (r.done == 0 && r.error.empty() && !r.cancelled)
        r.error = "ffmpeg could not decode any frames from " + spec.input;
    if (!encoded && !writer.lastError().empty())
        r.error = "ffmpeg: " + writer.lastError();
    else if (!encoded && r.error.empty())
        r.error = "ffmpeg reported a problem writing " + spec.output;
    r.ok = encoded && r.error.empty();
    return r;
}

Result runBatch(Pipeline& pipe, TuningParams params, const RenderConfig& cfg,
                const BatchSpec& spec, const ProgressFn& onProgress) {
    namespace fs = std::filesystem;
    Result r;
    const double t0 = glfwGetTime();

    std::vector<std::string> files = spec.files;
    if (files.empty() && !spec.dir.empty()) files = media::listImages(spec.dir);
    if (files.empty()) {
        r.error = spec.dir.empty() ? "no images selected"
                                   : "no images found in " + spec.dir;
        return r;
    }

    std::error_code ec;
    fs::create_directories(spec.outDir, ec);
    if (ec) { r.error = "cannot create output folder " + spec.outDir + ": " + ec.message(); return r; }

    double totalMs = 0.0;
    std::set<std::string> used;   // output names already written by this batch
    for (const std::string& f : files) {
        gfx::WorkScope scope;
        imageio::Image img;
        std::string why;
        if (!imageio::load(f, &img, &why)) {
            fprintf(stderr, "  skip %s\n", why.c_str());
            ++r.skipped;
            if (!reportSkip(onProgress, r, files.size(), totalMs, f)) { r.cancelled = true; break; }
            continue;
        }
        const std::string adj = imageio::describeAdjustments(img);
        if (!adj.empty()) fprintf(stderr, "  %s: %s\n", f.c_str(), adj.c_str());
        pipe.setSource(img.rgba.data(), img.w, img.h);

        // Two inputs with one stem (IMG_1.jpg and IMG_1.png, or the same name
        // in two dropped folders) would write one file twice and lose a
        // painting. The second gets a number.
        const std::string stem = fs::path(f).stem().string() + spec.suffix;
        fs::path out = fs::path(spec.outDir) / (stem + "." + spec.format);
        for (int n = 2; used.count(out.string()); ++n)
            out = fs::path(spec.outDir) / (stem + "_" + std::to_string(n) + "." + spec.format);
        used.insert(out.string());
        if (sameFile(f, out.string())) {
            fprintf(stderr, "  skip %s (the output would overwrite it; set a suffix)\n", f.c_str());
            ++r.skipped;
            if (!reportSkip(onProgress, r, files.size(), totalMs, f)) { r.cancelled = true; break; }
            continue;
        }

        // Every image stands alone, so nothing carries over between them.
        pipe.resetTemporal();
        renderOne(pipe, params, cfg, /*temporal=*/false);

        if (!writeImage(out.string(), pipe.readCanvas(), pipe.width(), pipe.height(),
                        spec.format)) {
            r.error = "could not write " + out.string();
            break;
        }

        totalMs += pipe.msTotal();
        ++r.done;

        Progress p;
        p.done = r.done + r.skipped;   // files handled, so it ends at total
        p.total = int64_t(files.size());
        p.msPerFrame = totalMs / double(r.done);
        p.drawn = pipe.lastDrawnCount();
        p.width = img.w;
        p.height = img.h;
        p.item = out.filename().string();
        if (!report(onProgress, p)) { r.cancelled = true; break; }
    }

    r.wallSeconds = glfwGetTime() - t0;
    r.gpuMsMean = r.done ? totalMs / double(r.done) : 0.0;
    r.ok = r.done > 0 && r.error.empty() && !r.cancelled;
    if (!r.ok && r.error.empty() && !r.cancelled) r.error = "every image failed to load";
    return r;
}

Result runFrames(Pipeline& pipe, TuningParams params, const RenderConfig& cfg,
                 const FramesSpec& spec, const ProgressFn& onProgress) {
    namespace fs = std::filesystem;
    Result r;
    const double t0 = glfwGetTime();

    const std::vector<std::string> frames = media::listImages(spec.dir);
    if (frames.empty()) {
        r.error = "no frames found in " + spec.dir;
        return r;
    }
    std::error_code ec;
    fs::create_directories(spec.outDir, ec);
    if (ec) { r.error = "cannot create output folder " + spec.outDir + ": " + ec.message(); return r; }

    // The caller chooses coherence; an explicit threshold of zero disables it.
    const bool temporal = params.frameDiffThreshold > 0.f;
    pipe.resetTemporal();
    double totalMs = 0.0;

    for (size_t i = 0; i < frames.size(); ++i) {
        gfx::WorkScope scope;
        imageio::Image img;
        std::string why;
        if (!imageio::load(frames[i], &img, &why)) {
            fprintf(stderr, "  skip %s\n", why.c_str());
            ++r.skipped;
            if (!reportSkip(onProgress, r, frames.size(), totalMs, frames[i])) { r.cancelled = true; break; }
            continue;
        }
        pipe.setSource(img.rgba.data(), img.w, img.h);

        renderOne(pipe, params, cfg, temporal);

        // Numbered by frames written, not by input index: a skipped input
        // would leave a gap, and ffmpeg's image2 reader stops at the first one.
        char name[64];
        snprintf(name, sizeof(name), "frame_%05lld.png", (long long)r.done);
        const std::string outPath = (fs::path(spec.outDir) / name).string();
        if (!writeImage(outPath, pipe.readCanvas(), pipe.width(), pipe.height(), "png")) {
            r.error = "could not write " + outPath;
            break;
        }

        totalMs += pipe.msTotal();
        ++r.done;

        Progress p;
        p.done = r.done + r.skipped;   // files handled, so it ends at total
        p.total = int64_t(frames.size());
        p.msPerFrame = totalMs / double(r.done);
        p.drawn = pipe.lastDrawnCount();
        p.width = img.w;
        p.height = img.h;
        if (!report(onProgress, p)) { r.cancelled = true; break; }
    }

    r.wallSeconds = glfwGetTime() - t0;
    r.gpuMsMean = r.done ? totalMs / double(r.done) : 0.0;
    r.ok = r.done > 0 && r.error.empty() && !r.cancelled;
    if (!r.ok && r.error.empty() && !r.cancelled) r.error = "no frames could be loaded";
    return r;
}

} // namespace jobs
