#include "media.h"

#include <algorithm>
#include <cctype>
#include <csignal>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>

#ifdef _WIN32
#include <io.h>
#define SBR_POPEN  _popen
#define SBR_PCLOSE _pclose
#define SBR_READ   "rb"
#define SBR_WRITE  "wb"
#else
// POSIX popen takes only "r" or "w"; macOS rejects "rb" with EINVAL.
#define SBR_POPEN  popen
#define SBR_PCLOSE pclose
#define SBR_READ   "r"
#define SBR_WRITE  "w"
#endif

namespace media {
namespace {

// Quotes one argument for the shell the pipe runs under. Windows' _popen hands
// the string to cmd.exe, which strips the *outer* pair of quotes from the whole
// command line -- so a command that starts with a quoted program path loses
// them and breaks. Wrapping the entire command in one more pair, done by
// `shellWrap` below, is the documented way round it.
#ifdef _WIN32
std::string q(const std::string& s) { return "\"" + s + "\""; }
#else
// /bin/sh: single quotes take everything literally ($, `, spaces), and an
// embedded single quote is closed, escaped and reopened.
std::string q(const std::string& s) {
    std::string out = "'";
    for (char c : s) {
        if (c == '\'') out += "'\\''";
        else out += c;
    }
    return out + "'";
}
#endif

std::string shellWrap(const std::string& cmd) {
#ifdef _WIN32
    return "\"" + cmd + "\"";
#else
    return cmd;
#endif
}

// Runs a command and returns its stdout. Empty on failure.
std::string capture(const std::string& cmd) {
    FILE* p = SBR_POPEN(shellWrap(cmd).c_str(), SBR_READ);
    if (!p) return {};
    std::string out;
    char buf[512];
    while (fgets(buf, sizeof(buf), p)) out += buf;
    SBR_PCLOSE(p);
    return out;
}

std::string trim(const std::string& s) {
    const size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return {};
    const size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

std::string lower(std::string s) {
    for (char& c : s) c = char(std::tolower((unsigned char)c));
    return s;
}

// ffprobe reports frame rates as exact rationals ("30000/1001").
double parseRate(const std::string& s) {
    const size_t slash = s.find('/');
    if (slash == std::string::npos) return atof(s.c_str());
    const double num = atof(s.substr(0, slash).c_str());
    const double den = atof(s.substr(slash + 1).c_str());
    return (den != 0.0) ? num / den : 0.0;
}

// `key=value` lines from ffprobe's default writer with wrappers off. Only the
// first occurrence of a key counts: the stream's fields come before the
// format's, and side data can repeat.
std::string field(const std::string& res, const std::string& key) {
    size_t pos = 0;
    while (pos < res.size()) {
        const size_t nl = res.find('\n', pos);
        const std::string line = trim(res.substr(pos, nl == std::string::npos
                                                      ? std::string::npos : nl - pos));
        if (line.size() > key.size() && line.compare(0, key.size(), key) == 0 &&
            line[key.size()] == '=')
            return line.substr(key.size() + 1);
        if (nl == std::string::npos) break;
        pos = nl + 1;
    }
    return {};
}

// ffmpeg's stderr goes to a log file so a failure can say *why*. With -v error
// it holds only errors, and the last non-empty line is the useful one.
std::string logPath(const char* role) {
    std::error_code ec;
    std::filesystem::path dir = std::filesystem::temp_directory_path(ec);
    if (ec) return {};
    return (dir / (std::string("paintify_ffmpeg_") + role + ".log")).string();
}

std::string lastLine(const std::string& path) {
    if (path.empty()) return {};
    std::ifstream f(path);
    std::string line, last;
    while (std::getline(f, line)) {
        line = trim(line);
        if (!line.empty()) last = line;
    }
    // "[out#0/mp4 @ 0x5555] Nothing was written..." -> drop the address tag.
    if (!last.empty() && last[0] == '[') {
        const size_t close = last.find("] ");
        if (close != std::string::npos) last = last.substr(close + 2);
    }
    return last;
}

std::string extOf(const std::string& path) {
    return lower(std::filesystem::path(path).extension().string());
}

// Audio a container takes as is. Anything else is re-encoded, because a copy
// into the wrong container fails at the header and loses the whole export.
bool audioCopyOk(const std::string& ext, const std::string& codec) {
    if (codec.empty()) return false;
    if (ext == ".mkv") return true;
    if (ext == ".webm") return codec == "opus" || codec == "vorbis";
    if (ext == ".mp4" || ext == ".m4v" || ext == ".mov")
        return codec == "aac" || codec == "mp3" || codec == "ac3" ||
               codec == "eac3" || codec == "alac";
    return false;
}

} // namespace

bool haveFfmpeg(std::string* whichMissing) {
    // Asked on every video open and export; the answer does not change while
    // the app runs, and each check is a process spawn (slow on Windows).
    static int known = -1;
    static std::string missing;
    if (known >= 0) {
        if (!known && whichMissing) *whichMissing = missing;
        return known == 1;
    }
#ifdef _WIN32
    const char* quiet = "";
#else
    const char* quiet = " 2>/dev/null";   // "command not found" is the answer, not noise
#endif
    known = 1;
    if (trim(capture(std::string("ffmpeg -version") + quiet)).empty()) {
        missing = "ffmpeg"; known = 0;
    } else if (trim(capture(std::string("ffprobe -version") + quiet)).empty()) {
        missing = "ffprobe"; known = 0;
    }
    if (!known && whichMissing) *whichMissing = missing;
    return known == 1;
}

bool probe(const std::string& path, VideoInfo* out, std::string* err) {
    // One call for the video stream, its rotation and the file's duration.
    const std::string res = capture(
        "ffprobe -v error -select_streams v:0 -show_entries "
        "stream=codec_name,width,height,r_frame_rate,avg_frame_rate,nb_frames,"
        "color_transfer:stream_side_data=rotation:stream_tags=rotate:"
        "format=duration -of default=noprint_wrappers=1 " + q(path));
    if (trim(res).empty()) {
        if (err) *err = "ffprobe could not read " + path;
        return false;
    }
    *out = VideoInfo{};
    out->codec  = field(res, "codec_name");
    out->width  = atoi(field(res, "width").c_str());
    out->height = atoi(field(res, "height").c_str());
    if (out->codec.empty() || out->width <= 0 || out->height <= 0) {
        if (err) *err = "no video stream in " + path;
        return false;
    }

    // Side data (current ffmpeg) or the legacy `rotate` tag. Either way the
    // decoder turns the picture upright, so the frames it emits are the
    // display size.
    std::string rot = field(res, "rotation");
    if (rot.empty()) rot = field(res, "TAG:rotate");
    out->rotation = atoi(rot.c_str());
    if (std::abs(out->rotation) % 180 == 90) std::swap(out->width, out->height);

    // avg_frame_rate is frames over duration, which is the rate a
    // variable-rate clip has to be resampled to; r_frame_rate is the
    // container's base rate and can be 2x or 90000/1 on such clips.
    const double avg = parseRate(field(res, "avg_frame_rate"));
    const double base = parseRate(field(res, "r_frame_rate"));
    out->fps = (avg > 0.0 && avg < 1000.0) ? avg : base;
    if (!(out->fps > 0.0 && out->fps < 1000.0)) out->fps = 30.0;

    out->duration = atof(field(res, "duration").c_str());
    if (out->duration > 0.0) {
        out->frames = int64_t(out->duration * out->fps + 0.5);
    } else {
        const std::string nb = field(res, "nb_frames");
        out->frames = (!nb.empty() && nb != "N/A") ? atoll(nb.c_str()) : 0;
        if (out->frames > 0) out->duration = double(out->frames) / out->fps;
    }

    const std::string trc = field(res, "color_transfer");
    out->hdr = (trc == "smpte2084" || trc == "arib-std-b67");

    out->audioCodec = trim(capture(
        "ffprobe -v error -select_streams a:0 -show_entries stream=codec_name "
        "-of default=noprint_wrappers=1:nokey=1 " + q(path)));
    out->hasAudio = !out->audioCodec.empty();
    return true;
}

bool Reader::open(const std::string& path, int w, int h, double fps, double start,
                  std::string* err) {
    close();
    m_frameBytes = size_t(w) * size_t(h) * 4;

    char ss[64] = "", rate[64] = "";
    if (start > 0.0) snprintf(ss, sizeof(ss), " -ss %.3f", start);
    // The fps filter resamples by timestamp to a constant rate. A constant-rate
    // clip passes through one-to-one; a variable-rate one gets frames dropped
    // or repeated so that frame n is at n/fps, which is what the writer's -r
    // assumes. `-map 0:v:0` decodes the stream probe() measured.
    if (fps > 0.0) snprintf(rate, sizeof(rate), " -vf fps=%.6f", fps);
    const std::string cmd =
        "ffmpeg -v error -nostdin" + std::string(ss) + " -i " + q(path) +
        " -map 0:v:0" + rate + " -f rawvideo -pix_fmt rgba -";
    m_pipe = SBR_POPEN(shellWrap(cmd).c_str(), SBR_READ);
    if (!m_pipe) {
        if (err) *err = "could not start ffmpeg to read " + path;
        return false;
    }
    return true;
}

bool Reader::read(std::vector<unsigned char>& rgba) {
    if (!m_pipe) return false;
    rgba.resize(m_frameBytes);

    // A pipe can hand back a short read without being at the end, so keep
    // going until the frame is whole.
    size_t got = 0;
    while (got < m_frameBytes) {
        const size_t n = fread(rgba.data() + got, 1, m_frameBytes - got, m_pipe);
        if (n == 0) break;
        got += n;
    }
    return got == m_frameBytes;
}

void Reader::close() {
    if (m_pipe) { SBR_PCLOSE(m_pipe); m_pipe = nullptr; }
}

bool Writer::open(const std::string& path, int w, int h, const EncodeOptions& opt,
                  std::string* err) {
    close();
#ifndef _WIN32
    // An ffmpeg that exits early (bad codec, full disk) must fail the next
    // write, not end the app with SIGPIPE. macOS also sets this at launch;
    // this covers every other POSIX build and the CLI.
    static const bool sigpipeIgnored = (std::signal(SIGPIPE, SIG_IGN), true);
    (void)sigpipeIgnored;
#endif
    m_frameBytes = size_t(w) * size_t(h) * 4;
    m_failed = false;
    m_lastError.clear();
    m_log = logPath("write");

    const std::string ext = extOf(path);
    const bool webm = (ext == ".webm");

    char size[64], rate[64], crf[32];
    snprintf(size, sizeof(size), "%dx%d", w, h);
    snprintf(rate, sizeof(rate), "%g", opt.fps > 0.0 ? opt.fps : 30.0);
    snprintf(crf, sizeof(crf), "%d", opt.crf);

    std::string cmd = "ffmpeg -v error -nostdin -y -f rawvideo -pix_fmt rgba -s ";
    cmd += size;
    cmd += " -r ";
    cmd += rate;
    cmd += " -i -";

    // Audio comes from the original file as a second input. `0:v` and `1:a?`
    // map our frames plus the source's audio if it has any -- the trailing `?`
    // makes the audio mapping optional, so a silent input still encodes.
    // No -shortest: the frames already span the source's video, and ffmpeg
    // 6's -shortest ends the video up to a few frames before the audio does
    // (worse at low rates: 10 fps lost 3 of 20 frames).
    const bool gif = (ext == ".gif");
    if (!opt.audioFrom.empty() && !gif) {
        cmd += " -i " + q(opt.audioFrom) + " -map 0:v -map 1:a:0?";
        if (audioCopyOk(ext, opt.audioCodec)) cmd += " -c:a copy";
        else if (webm)                        cmd += " -c:a libopus -b:a 160k";
        else                                  cmd += " -c:a aac -b:a 192k";
    }

    if (gif) {
        // GIF has no audio and 256 colours: build one palette for the whole
        // clip and dither into it, which is far cleaner than the default
        // web palette. Looping forever is what people expect of a GIF.
        cmd += " -vf " + q("split[a][b];[a]palettegen=stats_mode=diff[p];"
                           "[b][p]paletteuse=dither=sierra2_4a");
        cmd += " -loop 0";
    } else {
        // yuv420p because most players decode nothing else. It needs even
        // dimensions, so an odd frame gets one padded row or column rather than a
        // failed export. The RGB->YUV matrix is BT.709 and the stream says so:
        // left untagged, players guess BT.709 for HD while swscale converts with
        // BT.601, and every hue shifts a little.
        cmd += " -vf " + q("pad=ceil(iw/2)*2:ceil(ih/2)*2,"
                           "scale=out_color_matrix=bt709:out_range=tv,format=yuv420p");
        cmd += " -colorspace bt709 -color_primaries bt709 -color_trc bt709 -color_range tv";
    }
    if (webm) {
        // WebM takes VP8/VP9/AV1 only. -b:v 0 makes VP9's -crf constant quality.
        cmd += " -c:v libvpx-vp9 -b:v 0 -crf ";
        cmd += crf;
        cmd += " -row-mt 1";
    } else if (!gif) {
        cmd += " -c:v " + q(opt.codec) + " -preset " + q(opt.preset) + " -crf " + crf;
        if (ext == ".mp4" || ext == ".m4v" || ext == ".mov") cmd += " -movflags +faststart";
    }
    cmd += " " + q(path);
    if (!m_log.empty()) cmd += " 2>" + q(m_log);

    m_pipe = SBR_POPEN(shellWrap(cmd).c_str(), SBR_WRITE);
    if (!m_pipe) {
        if (err) *err = "could not start ffmpeg to write " + path;
        return false;
    }
    return true;
}

bool Writer::write(const std::vector<unsigned char>& rgba) {
    if (!m_pipe || m_failed) return false;
    if (rgba.size() < m_frameBytes) return false;
    const size_t n = fwrite(rgba.data(), 1, m_frameBytes, m_pipe);
    if (n != m_frameBytes) { m_failed = true; return false; }
    return true;
}

bool Writer::close() {
    if (!m_pipe) return !m_failed;
    const int status = SBR_PCLOSE(m_pipe);
    m_pipe = nullptr;
    const bool ok = status == 0 && !m_failed;
    if (!ok) m_lastError = lastLine(m_log);
    return ok;
}

// Exactly what stb_image can decode. `.webp` used to be listed here and is
// not: stb has no WebP decoder, so those files were collected and then failed
// on load with "unknown image type", which looks like a bug in the batch
// rather than an unsupported format.
bool isImageExtension(const std::string& path) {
    const std::string e = extOf(path);
    return e == ".png" || e == ".jpg" || e == ".jpeg" || e == ".bmp" ||
           e == ".tga" || e == ".gif" || e == ".psd" || e == ".hdr" ||
           e == ".ppm" || e == ".pgm";
}

bool isVideoExtension(const std::string& path) {
    const std::string e = extOf(path);
    return e == ".mp4" || e == ".mov" || e == ".mkv" || e == ".avi" ||
           e == ".webm" || e == ".m4v" || e == ".wmv" || e == ".flv" ||
           e == ".mpg" || e == ".mpeg" || e == ".ts";
}

namespace {

// "frame2" before "frame10": digit runs compare by value, the rest byte by
// byte. Numbered frames are often not zero-padded, and a plain sort plays
// 1, 10, 11, 2, ... in a frame sequence.
bool naturalLess(const std::string& a, const std::string& b) {
    auto digit = [](char c) { return c >= '0' && c <= '9'; };
    size_t i = 0, j = 0;
    while (i < a.size() && j < b.size()) {
        if (digit(a[i]) && digit(b[j])) {
            size_t i0 = i, j0 = j;
            while (i0 < a.size() && a[i0] == '0') ++i0;   // leading zeros
            while (j0 < b.size() && b[j0] == '0') ++j0;
            size_t i1 = i0, j1 = j0;
            while (i1 < a.size() && digit(a[i1])) ++i1;
            while (j1 < b.size() && digit(b[j1])) ++j1;
            const size_t la = i1 - i0, lb = j1 - j0;
            if (la != lb) return la < lb;                  // more digits, bigger
            const int c = a.compare(i0, la, b, j0, lb);
            if (c != 0) return c < 0;
            i = i1;
            j = j1;
        } else {
            if (a[i] != b[j]) return (unsigned char)a[i] < (unsigned char)b[j];
            ++i;
            ++j;
        }
    }
    if ((i < a.size()) != (j < b.size())) return j < b.size();   // prefix first
    return a < b;   // equal by value ("07" vs "7"): any fixed order will do
}

} // namespace

std::vector<std::string> listImages(const std::string& dir) {
    namespace fs = std::filesystem;
    std::vector<std::string> out;
    std::error_code ec;
    // increment(ec) rather than a range-for: the range-for's operator++ throws
    // on a permission error halfway through a listing, and nothing catches it.
    fs::directory_iterator it(dir, ec), end;
    for (; !ec && it != end; it.increment(ec)) {
        if (!it->is_regular_file(ec)) continue;
        const std::string p = it->path().string();
        if (isImageExtension(p)) out.push_back(p);
    }
    std::sort(out.begin(), out.end(), naturalLess);
    return out;
}

double lastSeekable(const VideoInfo& info) {
    if (info.duration <= 0.0) return 0.0;
    const double frame = 1.0 / (info.fps > 0.0 ? info.fps : 30.0);
    return std::max(0.0, info.duration - std::max(1.5 * frame, 0.1));
}

namespace {

bool readOneFrame(const std::string& path, double seconds, int w, int h,
                  std::vector<unsigned char>& rgba) {
    char ss[64];
    snprintf(ss, sizeof(ss), "%.3f", seconds < 0.0 ? 0.0 : seconds);

    // -ss before -i is the fast seek: ffmpeg jumps to the nearest keyframe
    // instead of decoding from the start, which is what makes scrubbing
    // usable. -frames:v 1 stops after the single frame we want.
    const std::string cmd =
        "ffmpeg -v error -nostdin -ss " + std::string(ss) + " -i " + q(path) +
        " -map 0:v:0 -frames:v 1 -f rawvideo -pix_fmt rgba -";

    FILE* p = SBR_POPEN(shellWrap(cmd).c_str(), SBR_READ);
    if (!p) return false;

    const size_t want = size_t(w) * size_t(h) * 4;
    rgba.resize(want);
    size_t got = 0;
    while (got < want) {
        const size_t n = fread(rgba.data() + got, 1, want - got, p);
        if (n == 0) break;
        got += n;
    }
    SBR_PCLOSE(p);
    return got == want;
}

} // namespace

bool readFrameAt(const std::string& path, double seconds, int w, int h,
                 std::vector<unsigned char>& rgba) {
    if (readOneFrame(path, seconds, w, h, rgba)) return true;
    // Near the end of a variable-rate clip the last frame can start well
    // before duration - 1 frame, and a seek past it yields nothing. One step
    // back finds it rather than reporting a decode failure.
    return seconds > 0.0 && readOneFrame(path, std::max(0.0, seconds - 1.0), w, h, rgba);
}

} // namespace media
