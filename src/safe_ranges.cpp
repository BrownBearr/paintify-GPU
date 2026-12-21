#include "safe_ranges.h"

#include <algorithm>
#include <cstddef>
#include <cmath>

namespace safe {
namespace {

// Clamps `v` to [lo, hi], or sets it to `def` when it is not a number.
// Counts a change only when the value actually moved.
struct Fixer {
    int changed = 0;
    void f(float& v, float lo, float hi, float def) {
        const float before = v;
        v = std::isfinite(v) ? std::clamp(v, lo, hi) : def;
        if (!(v == before)) ++changed;   // NaN != NaN counts too
    }
    void i(int& v, int lo, int hi) {
        const int before = v;
        v = std::clamp(v, lo, hi);
        if (v != before) ++changed;
    }
};

} // namespace

int sanitize(TuningParams& p) {
    static const TuningParams d;
    Fixer x;
    x.f(p.threshold,          0.f, 1000.f, d.threshold);
    x.f(p.maxStrokeLength,    0.f, 1024.f, d.maxStrokeLength);
    x.f(p.minStrokeLength,    0.f, 1024.f, d.minStrokeLength);
    x.f(p.curvature,          0.f, 1.f,    d.curvature);
    x.f(p.gridFactor,         0.05f, 16.f, d.gridFactor);
    x.f(p.opacity,            0.f, 1.f,    d.opacity);
    x.f(p.tensorSigma,        0.f, 128.f,  d.tensorSigma);
    x.f(p.jitterHue,          0.f, 1.f,    d.jitterHue);
    x.f(p.jitterSat,          0.f, 1.f,    d.jitterSat);
    x.f(p.jitterVal,          0.f, 1.f,    d.jitterVal);
    x.f(p.sizeJitter,         0.f, 1.f,    d.sizeJitter);
    x.f(p.angleJitter,        0.f, 180.f,  d.angleJitter);
    x.f(p.opacityJitter,      0.f, 1.f,    d.opacityJitter);
    x.f(p.texStrength,        0.f, 1.f,    d.texStrength);
    x.f(p.texTaper,           0.f, 1.f,    d.texTaper);
    x.f(p.dryBrush,           0.f, 1.f,    d.dryBrush);
    x.f(p.impastoStrength,    0.f, 4.f,    d.impastoStrength);
    x.f(p.impastoLight,       0.f, 4.f,    d.impastoLight);
    x.f(p.lightAngle,     -3600.f, 3600.f, d.lightAngle);
    x.f(p.frameDiffThreshold, 0.f, 255.f,  d.frameDiffThreshold);
    x.f(p.jitterPerFrame,     0.f, 1.f,    d.jitterPerFrame);
    x.f(p.relaxAreaWeight,    0.f, 10.f,   d.relaxAreaWeight);
    x.f(p.relaxMoveScale,     0.f, 8.f,    d.relaxMoveScale);
    x.f(p.relaxCandidates,    1.f, 16.f,   d.relaxCandidates);
    x.f(p.relaxRemove,        0.f, 10.f,   d.relaxRemove);
    x.f(p.etfRadius,          1.f, 12.f,   d.etfRadius);
    return x.changed;
}

int sanitize(RenderConfig& cfg) {
    static const RenderConfig d;
    Fixer x;
    // Radii below 1 mean "no layer" and are dropped by the pipeline, so only
    // the top and non-numbers need handling here.
    for (float& r : cfg.radii) {
        if (std::isnan(r)) continue;
        x.f(r, -1.f, kMaxRadius, 0.f);
    }
    x.f(cfg.bristleDensity, 1.f, 64.f, d.bristleDensity);
    x.f(cfg.freshPaint,     0.f, 1.f,  d.freshPaint);
    // The same ranges the panel offers.
    x.i(cfg.passesPerLayer,  1, 32);
    x.i(cfg.relaxIterations, 0, 16);
    x.i(cfg.relaxSubPasses,  1, 16);
    x.i(cfg.etfIterations,   0, 8);
    x.i(cfg.flowLevels,      0, 6);
    x.i(cfg.flowIterations,  1, 6);
    // Per-layer overrides use NaN for "inherit", so only infinity is wrong.
    for (LayerSpec& l : cfg.layerSpecs) {
        float* v[6] = {&l.maxLen, &l.minLen, &l.threshold, &l.curvature, &l.opacity, &l.gridFactor};
        const float lo[6] = {0.f, 0.f, 0.f, 0.f, 0.f, 0.05f};
        const float hi[6] = {1024.f, 1024.f, 1000.f, 1.f, 1.f, 16.f};
        for (int k = 0; k < 6; ++k)
            if (!std::isnan(*v[k])) x.f(*v[k], lo[k], hi[k], NAN);
    }
    return x.changed;
}

int sanitize(StyleParams& st) {
    static const StyleParams d;
    Fixer x;
    // Everything: finite, and within a magnitude no setting needs.
    float* v = reinterpret_cast<float*>(&st);
    const float* dv = reinterpret_cast<const float*>(&d);
    const size_t n = sizeof(StyleParams) / sizeof(float);
    const size_t timeIdx = offsetof(StyleParams, time) / sizeof(float);
    const size_t seedIdx = offsetof(StyleParams, seed) / sizeof(float);
    for (size_t k = 0; k < n; ++k) {
        // Frame counter and seed only feed hashes; any finite value is fine.
        const float lim = (k == timeIdx || k == seedIdx) ? 3.0e38f : 1.0e4f;
        x.f(v[k], -lim, lim, dv[k]);
    }
    // What sets the size of a stroke's quad, and so the pixels each stroke
    // shades (stroke.vert: radius * width, plus the end caps and soft edge).
    x.f(st.widthScale, 0.05f, 4.f, d.widthScale);
    for (auto& l : st.layerB) x.f(l[0], 0.05f, 4.f, 1.f);
    x.f(st.capFrac,  -1.f, 4.f, d.capFrac);
    x.f(st.endJag,    0.f, 1.f, d.endJag);
    x.f(st.edgeRough, 0.f, 1.f, d.edgeRough);
    x.f(st.edgeSoft,  0.f, 128.f, d.edgeSoft);   // px, scaled with the image
    // Colours.
    x.f(st.groundR, 0.f, 1.f, d.groundR);
    x.f(st.groundG, 0.f, 1.f, d.groundG);
    x.f(st.groundB, 0.f, 1.f, d.groundB);
    for (auto& c : st.palette)
        for (int k = 0; k < 3; ++k) x.f(c[k], 0.f, 1.f, 0.f);
    x.f(st.paletteCount, 0.f, 16.f, d.paletteCount);
    return x.changed;
}

} // namespace safe
