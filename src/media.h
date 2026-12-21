#pragma once
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

// Video in and out, by piping raw RGBA frames through ffmpeg.
//
// ffmpeg is a child process rather than a linked library on purpose: libav*
// would add a large build dependency and a container/codec matrix to maintain,
// for a renderer whose job is the painting. Frames cross the pipe as raw RGBA,
// which is exactly the format setSource() and readCanvas() already use, so
// there is no conversion on this side at all.
//
// Requires ffmpeg and ffprobe on PATH. `haveFfmpeg()` says whether they are
// there, so the caller can fail with something useful instead of a broken pipe.
namespace media {

bool haveFfmpeg(std::string* whichMissing = nullptr);

struct VideoInfo {
    // Display size: the coded size with the container's rotation applied,
    // because that is what ffmpeg's decoder emits (it autorotates). A
    // portrait phone clip is stored 1920x1080 with rotate=90 and decodes to
    // 1080x1920 -- reading it at the coded size keeps the byte count and
    // shears every frame.
    int width = 0, height = 0;
    // Average rate. Phone and screen recordings are often variable-rate; the
    // reader resamples them to this constant rate so the writer's -r is true.
    double fps = 0.0;
    double duration = 0.0;  // seconds, 0 when unknown
    int64_t frames = 0;     // estimate at `fps`; 0 when unknown
    int rotation = 0;       // degrees, as stored
    bool hasAudio = false;
    bool hdr = false;       // PQ or HLG transfer: decoded without tone mapping
    std::string codec;
    std::string audioCodec;
};

// Reads stream metadata with ffprobe. False if the file cannot be opened or
// has no video stream.
bool probe(const std::string& path, VideoInfo* out, std::string* err);

// Decodes to raw RGBA, one frame at a time.
class Reader {
public:
    ~Reader() { close(); }
    // `fps` > 0 resamples to that constant rate (drops or repeats frames by
    // timestamp), which is what keeps a variable-rate clip in sync with its
    // audio once the writer stamps frames at a constant rate. `start` seeks.
    bool open(const std::string& path, int w, int h, double fps, double start,
              std::string* err);
    // Fills `rgba` with w*h*4 bytes. False at end of stream.
    bool read(std::vector<unsigned char>& rgba);
    void close();

private:
    FILE* m_pipe = nullptr;
    size_t m_frameBytes = 0;
};

struct EncodeOptions {
    double fps = 30.0;
    int crf = 21;                 // x264 quality; lower is better
    std::string codec = "libx264";
    std::string preset = "slow";
    // Takes the audio from this file, when it has any. Empty = no audio.
    // Copied when the target container accepts `audioCodec` as is, otherwise
    // re-encoded to AAC (Opus for WebM).
    std::string audioFrom;
    std::string audioCodec;
};

// Encodes raw RGBA frames. Writing is synchronous but ffmpeg buffers, so the
// GPU is not usually waiting on it.
class Writer {
public:
    ~Writer() { close(); }
    bool open(const std::string& path, int w, int h, const EncodeOptions& opt,
              std::string* err);
    bool write(const std::vector<unsigned char>& rgba);
    // Closes the pipe and waits for ffmpeg to finish writing the container.
    // Returns ffmpeg's exit status, so a failed encode is not silent.
    bool close();
    // ffmpeg's own last error line, when it printed one. Empty otherwise.
    const std::string& lastError() const { return m_lastError; }

private:
    FILE* m_pipe = nullptr;
    size_t m_frameBytes = 0;
    bool m_failed = false;
    std::string m_log;
    std::string m_lastError;
};

// Image files in a directory, in natural order (frame2 before frame10), for
// batch and frame-sequence mode.
std::vector<std::string> listImages(const std::string& dir);

// Path classification, so the drop handler and the GUI agree on what a file is.
bool isImageExtension(const std::string& path);
bool isVideoExtension(const std::string& path);

// The latest time a seek can land on and still get a frame: the last frame
// starts one frame before the end, and fast seeks land on a keyframe.
double lastSeekable(const VideoInfo& info);

// One decoded frame at `seconds`, for the preview. Seeks rather than streams,
// so scrubbing does not need the whole clip decoded. Returns false if ffmpeg
// could not produce a full frame (past the end, for instance).
bool readFrameAt(const std::string& path, double seconds, int w, int h,
                 std::vector<unsigned char>& rgba);

} // namespace media
