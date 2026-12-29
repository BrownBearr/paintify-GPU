#pragma once
#include "gl_util.h"

#include <array>
#include <string>

// Wet paint: a second renderer inside Paintify that turns the source into
// physical-looking paint while keeping its colours. Every look is made of
// marks with thickness, then lit by one light; no look is a flat filter.
// Ported from the WebGL2 prototype in docs/wet_paint.md.
//
//   source -> flow field (structure tensor, two blurs) -> strokes laid back
//   to front into three relief targets -> one lighting pass -> colour hold
//
// It shares the source texture and the output path (readCanvas, blit,
// export, video) with the stroke renderer, nothing else.

constexpr int kWetPaintCount = 12;
constexpr int kWetMaxLayers = 5;

struct WetPaintInfo {
    const char* id;
    const char* name;
    const char* note;
    const char* knob;          // the paint's own control
    float unit;                // stroke size in 1/1400 of the long side
    float knobDefault, detail, relief, lock, wet, backLight;
    float area;                // stroke area in units^2, sets stroke count
    int seg;                   // segments along a stroke
    float trace;               // how closely strokes bend with the flow
    float clip;                // colour drift that ends a stroke (>= 9: never)
    float minLen;              // shortest stroke, in half widths
    int layers;
    float layerScale[kWetMaxLayers];
    float layerCover[kWetMaxLayers];
    bool top;                  // has a coat over the strokes (cracked glaze)
};

const WetPaintInfo& wetPaintInfo(int index);
// Index of a paint by id ("impasto") or name ("Palette knife"), -1 if none.
int wetPaintIndex(const std::string& idOrName);

// One paint's settings. Each paint keeps its own, as in the prototype, so
// switching paints and back does not lose a tuned look.
struct WetPaintSettings {
    float size = 1.f;          // Stroke size
    float detail = .5f;        // Fine strokes
    float flow = 1.f;          // Follow image
    float knob = .5f;          // the paint's own knob
    float relief = 1.f;        // Thickness (lighting only)
    float wet = 1.f;           // Wet shine (lighting only)
    float lock = .6f;          // Hold true colour
};
WetPaintSettings wetDefaults(int paint);

// All four-byte fields, no padding: the pipeline hashes it bytewise to tell
// whether a still needs repainting.
struct WetParams {
    int enabled = 0;
    int paint = 0;
    int second = -1;           // a second paint, -1 = none
    int mask = 0;              // where it goes: shadows, cool, quiet, greyer, left side
    float cut = .45f;          // how much of the picture it takes
    float boil = .25f;         // hand wobble on video
    int hold = 1;              // repaint every n-th video frame (2 = on twos)
    float lightX = -.2f;       // light position over the picture, y up:
    float lightY = 1.25f;      //   (0,0) bottom left, (1,1) top right
    float lightZ = .5f;        //   height, in long sides
    std::array<WetPaintSettings, kWetPaintCount> set;

    WetParams() { for (int i = 0; i < kWetPaintCount; ++i) set[size_t(i)] = wetDefaults(i); }
    WetPaintSettings& cur() { return set[size_t(paint)]; }
    const WetPaintSettings& cur() const { return set[size_t(paint)]; }
};

class WetPaint {
public:
    bool init(std::string* err);
    void shutdown();
    // Rebuilds the shared programs and forgets the per-paint ones, which are
    // then rebuilt on first use. Returns false with err set on a compile error.
    bool reloadShaders(std::string* err);
    bool shadersChanged() const;

    // Paints `srcTex` (Paintify's RGBA8 source, top row first, mipped) at
    // w x h into output(). `newFrame` advances the wobble counter (video).
    void render(GLuint srcTex, int w, int h, const WetParams& p, bool newFrame);
    // RGBA16F, display-encoded colour, top row first, like the canvas.
    GLuint output() const { return m_out; }       // RGBA8, top row first
    GLuint outputFbo() const { return m_outFbo; }
    double lastMs() const { return m_timer.ms(); }
    const std::string& lastError() const { return m_err; }

private:
    struct Target { GLuint fbo = 0; GLuint tex[3] = {0, 0, 0}; };
    struct PaintProgs { glu::Program back, top, mark; bool tried = false, ok = false; };

    void resize(int w, int h);
    void freeTargets();
    Target makeTarget();
    void freeTarget(Target& t);
    PaintProgs& progs(int paint);
    void setCommon(const glu::Program& pr, const WetPaintInfo& m, const WetPaintSettings& s) const;
    void prepare(GLuint srcTex);
    void lightImages(GLuint w0, GLuint w1, GLuint w2) const;
    void lay(Target& t, int paint, const WetPaintSettings& s, float boil, int slot);

    int m_w = 0, m_h = 0, m_aw = 0, m_ah = 0;
    float m_ak = 1.f;          // full size / analysis size
    glu::Program m_prep, m_light;
    PaintProgs m_paint[kWetPaintCount];
    GLuint m_srcTex = 0;
    GLuint m_t0 = 0, m_t1 = 0, m_t2 = 0, m_flowTex = 0;
    GLuint m_lit = 0, m_lin = 0, m_out = 0, m_outFbo = 0;
    Target m_layer[2], m_mix;
    GLuint m_indirect = 0, m_vao = 0;
    float m_tick = 0.f;
    glu::GpuTimer m_timer;
    std::string m_err;
};
