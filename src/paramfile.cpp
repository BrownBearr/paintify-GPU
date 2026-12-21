#include "paramfile.h"
#include "safe_ranges.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>

namespace paramfile {
namespace {

// One table drives both directions. Adding a slider means adding a row here and
// nowhere else, which is the only way save and load stay in step -- two
// hand-written lists would have drifted by the second new parameter.
struct Field {
    const char* key;
    float TuningParams::* member;
};

const Field kFields[] = {
    {"threshold",        &TuningParams::threshold},
    {"max-length",       &TuningParams::maxStrokeLength},
    {"min-length",       &TuningParams::minStrokeLength},
    {"curvature",        &TuningParams::curvature},
    {"grid-factor",      &TuningParams::gridFactor},
    {"opacity",          &TuningParams::opacity},
    {"tensor-sigma",     &TuningParams::tensorSigma},
    {"jitter-hue",       &TuningParams::jitterHue},
    {"jitter-sat",       &TuningParams::jitterSat},
    {"jitter-val",       &TuningParams::jitterVal},
    {"size-jitter",      &TuningParams::sizeJitter},
    {"angle-jitter",     &TuningParams::angleJitter},
    {"opacity-jitter",   &TuningParams::opacityJitter},
    {"brush-texture",    &TuningParams::texStrength},
    {"texture-taper",    &TuningParams::texTaper},
    {"dry-brush",        &TuningParams::dryBrush},
    {"impasto",          &TuningParams::impastoStrength},
    {"impasto-light",    &TuningParams::impastoLight},
    {"light-angle",      &TuningParams::lightAngle},
    {"temporal-diff",    &TuningParams::frameDiffThreshold},
    {"jitter-per-frame", &TuningParams::jitterPerFrame},
    {"relax-area",       &TuningParams::relaxAreaWeight},
    {"relax-move",       &TuningParams::relaxMoveScale},
    {"relax-candidates", &TuningParams::relaxCandidates},
    {"relax-remove",     &TuningParams::relaxRemove},
    {"etf-radius",       &TuningParams::etfRadius},
};

// Every StyleParams member under its name in style.h, written as
// `style.<name> value` (an array on one line). Keyed lines mean a field can be
// added, moved or retired without changing what any other saved value means;
// version 1 wrote the struct as one run of floats in layout order, so a
// reordered field silently became another knob.
struct StyleField {
    const char* key;
    size_t offset;   // in floats
    int count;
};

#define SF(name) {#name, offsetof(StyleParams, name) / sizeof(float), \
                  int(sizeof(StyleParams::name) / sizeof(float))}
constexpr StyleField kStyleFields[] = {
    SF(enabled), SF(brushModel), SF(strokesOff), SF(widthScale), SF(tip), SF(capFrac),
    SF(taperStart), SF(taperEnd), SF(tipMin), SF(swell), SF(bristles), SF(bristleClump),
    SF(bristleContrast), SF(bristleAlpha), SF(colorJitter), SF(load), SF(dryout), SF(dryTooth),
    SF(streakNoise), SF(streakLen), SF(edgeRough), SF(edgeSoft), SF(endJag), SF(pickup),
    SF(smear), SF(smearLen), SF(impasto), SF(ridge), SF(startBlob), SF(flatten), SF(groove),
    SF(groovePx), SF(grooveColor), SF(fieldMode), SF(fieldMix), SF(fallbackAngle),
    SF(coherenceMin), SF(minFieldMag), SF(vortexX), SF(vortexY), SF(vortexSpiral),
    SF(vortexRadius), SF(patchCell), SF(patchJitter), SF(patchQuant), SF(perturb),
    SF(perturbScale), SF(curlScale), SF(waveLen), SF(waveAmp), SF(waveAngle), SF(fallbackMode),
    SF(paletteCount), SF(palettePull), SF(labJitterL), SF(labJitterAB), SF(saturation),
    SF(value), SF(contrast), SF(lift), SF(warmCool), SF(tenebrism), SF(fauve), SF(fleckProb),
    SF(hueShift), SF(optical), SF(valueGate), SF(ink), SF(support), SF(supportScale), SF(weave),
    SF(underOpacity), SF(groundR), SF(groundG), SF(groundB), SF(groundMode), SF(finish),
    SF(reliefScale), SF(impastoLight), SF(specular), SF(shininess), SF(lightX), SF(lightY),
    SF(elevation), SF(varnish), SF(varnishR), SF(varnishG), SF(varnishB), SF(crackle),
    SF(crackleSize), SF(vignette), SF(grain), SF(finalSat), SF(finalContrast), SF(licStrength),
    SF(licLength), SF(contour), SF(contourWidth), SF(contourThreshold), SF(contourWobble),
    SF(contourR), SF(contourG), SF(contourB), SF(contourSigma), SF(kuwahara), SF(outline),
    SF(outlineWidth), SF(outlineContrast), SF(halftone), SF(halftoneSpacing), SF(caustics),
    SF(causticScale), SF(watercolor), SF(edgeDarken), SF(granulation), SF(bokashi), SF(rain),
    SF(rainAngle), SF(rainDensity), SF(rainLength), SF(rainAlpha), SF(seed), SF(time),
    SF(flatMottle), SF(woodgrain), SF(posterize), SF(facet), SF(facetCell), SF(autoVortex),
    SF(border), SF(temporalRefresh), SF(pad1), SF(palette), SF(layerA), SF(layerB),
};
#undef SF

// The table must cover the struct exactly, in order, so that a member added to
// style.h without a row here fails the build instead of not being saved.
constexpr bool styleFieldsCoverStruct() {
    size_t next = 0;
    for (const StyleField& f : kStyleFields) {
        if (f.offset != next) return false;
        next += size_t(f.count);
    }
    return next == sizeof(StyleParams) / sizeof(float);
}
static_assert(styleFieldsCoverStruct(), "kStyleFields must list every StyleParams member in order");

const StyleField* findStyleField(const std::string& name) {
    for (const StyleField& f : kStyleFields)
        if (name == f.key) return &f;
    return nullptr;
}

const char* underpaintName(Underpaint u) {
    switch (u) {
        case Underpaint::None:    return "none";
        case Underpaint::Average: return "average";
        default:                  return "blur";
    }
}

} // namespace

std::vector<float> parseRadii(const std::string& s) {
    std::vector<float> out;
    const char* p = s.c_str();
    while (*p) {
        char* end = nullptr;
        const float v = std::strtof(p, &end);
        if (end == p) { ++p; continue; }
        if (v >= 1.f && std::isfinite(v)) out.push_back(std::min(v, safe::kMaxRadius));
        p = end;
        while (*p == ',' || *p == ' ' || *p == ';') ++p;
    }
    if (out.empty()) out.push_back(4.f);
    std::sort(out.begin(), out.end(), std::greater<float>());
    if (out.size() > SBR_MAX_LAYERS) out.resize(SBR_MAX_LAYERS);
    return out;
}

std::string radiiToString(const std::vector<float>& r) {
    std::string s;
    char buf[32];
    for (size_t i = 0; i < r.size(); ++i) {
        snprintf(buf, sizeof(buf), "%g", r[i]);
        if (i) s += ", ";
        s += buf;
    }
    return s;
}

bool save(const std::string& path, const TuningParams& p, const RenderConfig& cfg,
          std::string* err, const StyleParams* st, const std::string& styleKey) {
    std::ofstream f(path);
    if (!f) {
        if (err) *err = "could not write " + path;
        return false;
    }

    f << "# Paintify parameters\n";
    f << "version 2\n\n";
    f << "radii " << radiiToString(cfg.radii) << "\n";
    f << "underpaint " << underpaintName(cfg.underpaint) << "\n";
    f << "bristle-density " << cfg.bristleDensity << "\n";
    f << "passes " << cfg.passesPerLayer << "\n";
    f << "relax-iterations " << cfg.relaxIterations << "\n";
    f << "relax-subpasses " << cfg.relaxSubPasses << "\n";
    f << "etf-iterations " << cfg.etfIterations << "\n";
    f << "flow-levels " << cfg.flowLevels << "\n";
    f << "flow-iterations " << cfg.flowIterations << "\n";
    f << "fresh-paint " << cfg.freshPaint << "\n\n";

    for (const Field& fl : kFields)
        f << fl.key << ' ' << (p.*fl.member) << '\n';

    if (st && st->enabled > 0.5f) {
        f << "\n# brush style\n";
        if (!styleKey.empty()) f << "style " << styleKey << "\n";
        for (size_t i = 0; i < cfg.layerSpecs.size(); ++i) {
            const LayerSpec& l = cfg.layerSpecs[i];
            f << "layer " << i << ' ' << l.maxLen << ' ' << l.minLen << ' ' << l.threshold << ' '
              << l.curvature << ' ' << l.opacity << ' ' << l.gridFactor << '\n';
        }
        // Every knob of the brush, field, colour, ground and finish, including
        // anything tweaked in the GUI and the ones at their defaults: a later
        // build may change a default, and the look should not change with it.
        const float* v = reinterpret_cast<const float*>(st);
        for (const StyleField& sf : kStyleFields) {
            if (std::strncmp(sf.key, "pad", 3) == 0) continue;
            f << "style." << sf.key;
            for (int k = 0; k < sf.count; ++k) f << ' ' << v[sf.offset + size_t(k)];
            f << '\n';
        }
    }

    // close() flushes: a full disk shows up here, not at the first write.
    f.close();
    if (f.fail()) {
        if (err) *err = "write failed on " + path;
        return false;
    }
    return true;
}

bool load(const std::string& path, TuningParams* p, RenderConfig* cfg,
          std::string* err, StyleParams* st, std::string* styleKey, bool* haveStyle) {
    std::ifstream f(path);
    if (!f) {
        if (err) *err = "could not read " + path;
        return false;
    }
    if (haveStyle) *haveStyle = false;
    bool clearedLayers = false;

    int unknown = 0;
    bool styleResized = false;
    std::string line;
    while (std::getline(f, line)) {
        const size_t hash = line.find('#');
        if (hash != std::string::npos) line.resize(hash);

        std::istringstream ls(line);
        std::string key;
        if (!(ls >> key) || key.empty()) continue;

        // `radii` is the one value that is a list, so it takes the rest of the
        // line rather than a single token.
        if (key == "radii") {
            std::string rest;
            std::getline(ls, rest);
            if (cfg) cfg->radii = parseRadii(rest);
            continue;
        }
        if (key.compare(0, 6, "style.") == 0) {
            const StyleField* sf = findStyleField(key.substr(6));
            if (!sf) { ++unknown; continue; }
            if (st) {
                float* v = reinterpret_cast<float*>(st);
                std::string tok;
                for (int k = 0; k < sf->count && (ls >> tok); ++k)
                    v[sf->offset + size_t(k)] = std::strtof(tok.c_str(), nullptr);
                if (haveStyle) *haveStyle = true;
            }
            continue;
        }
        // Version 1's style block: the struct as one run of floats.
        if (key == "style-block") {
            std::vector<float> vals;
            std::string tok;
            while (ls >> tok) vals.push_back(std::strtof(tok.c_str(), nullptr));
            // A build with a different style layout wrote a different count.
            // Fields are added at the end of StyleParams, so the common prefix
            // still means the same thing; the rest keep the caller's values.
            // Dropping the whole look instead made every saved look stop
            // loading the day the block grew.
            const size_t n = std::min(vals.size(), sizeof(StyleParams) / sizeof(float));
            if (st && n > 0) {
                std::memcpy(static_cast<void*>(st), vals.data(), n * sizeof(float));
                if (haveStyle) *haveStyle = true;
                styleResized = vals.size() != sizeof(StyleParams) / sizeof(float);
            }
            continue;
        }
        if (key == "layer") {
            int idx = -1;
            std::string t[6];
            if (!(ls >> idx >> t[0] >> t[1] >> t[2] >> t[3] >> t[4] >> t[5]) || idx < 0 || idx >= 8) continue;
            if (cfg) {
                if (!clearedLayers) { cfg->layerSpecs.clear(); clearedLayers = true; }
                if (cfg->layerSpecs.size() <= size_t(idx)) cfg->layerSpecs.resize(size_t(idx) + 1);
                LayerSpec& l = cfg->layerSpecs[size_t(idx)];
                float* dst[6] = {&l.maxLen, &l.minLen, &l.threshold, &l.curvature, &l.opacity, &l.gridFactor};
                for (int k = 0; k < 6; ++k) *dst[k] = std::strtof(t[k].c_str(), nullptr);
            }
            continue;
        }

        std::string value;
        if (!(ls >> value)) continue;

        if (key == "version") {
            if (value != "1" && value != "2") {
                if (err) *err = "unsupported Paintify settings version " + value;
                return false;
            }
            continue;
        }
        if (key == "style") {
            if (styleKey) *styleKey = value;
            continue;
        }
        if (key == "underpaint") {
            if (cfg) cfg->underpaint = (value == "none")    ? Underpaint::None
                                     : (value == "average") ? Underpaint::Average
                                                            : Underpaint::Blur;
            continue;
        }
        if (key == "bristle-density") {
            if (cfg) cfg->bristleDensity = std::strtof(value.c_str(), nullptr);
            continue;
        }
        if (key == "passes") {
            if (cfg) cfg->passesPerLayer = std::clamp(atoi(value.c_str()), 1, 32);
            continue;
        }
        // Integer settings are clamped to the ranges the panel offers: a
        // hand-edited or foreign file asking for 500 ETF passes would stall
        // every repaint for seconds and can trip a GPU driver reset.
        if (key == "relax-iterations") {
            if (cfg) cfg->relaxIterations = std::clamp(atoi(value.c_str()), 0, 16);
            continue;
        }
        if (key == "relax-subpasses") {
            if (cfg) cfg->relaxSubPasses = std::clamp(atoi(value.c_str()), 1, 16);
            continue;
        }
        if (key == "etf-iterations") {
            if (cfg) cfg->etfIterations = std::clamp(atoi(value.c_str()), 0, 8);
            continue;
        }
        if (key == "flow-levels") {
            if (cfg) cfg->flowLevels = std::clamp(atoi(value.c_str()), 0, 6);
            continue;
        }
        if (key == "fresh-paint") {
            if (cfg) cfg->freshPaint = std::clamp(std::strtof(value.c_str(), nullptr), 0.f, 1.f);
            continue;
        }
        if (key == "flow-iterations") {
            if (cfg) cfg->flowIterations = std::clamp(atoi(value.c_str()), 1, 6);
            continue;
        }

        bool matched = false;
        for (const Field& fl : kFields) {
            if (key == fl.key) {
                if (p) p->*fl.member = std::strtof(value.c_str(), nullptr);
                matched = true;
                break;
            }
        }
        if (!matched) ++unknown;
    }

    // A hand-edited or damaged file can hold NaN or a value that would hang
    // the GPU; bring every value into range and say so.
    int fixed = 0;
    if (p) fixed += safe::sanitize(*p);
    if (cfg) fixed += safe::sanitize(*cfg);
    if (st) fixed += safe::sanitize(*st);

    // Not fatal: a file from a newer build loads whatever this one knows.
    if ((unknown || styleResized || fixed) && err) {
        char buf[160];
        if (unknown)
            snprintf(buf, sizeof(buf), "%d setting%s from a newer version ignored",
                     unknown, unknown == 1 ? "" : "s");
        else if (styleResized)
            snprintf(buf, sizeof(buf), "brush style saved by another version; check the look");
        else
            snprintf(buf, sizeof(buf), "%d value%s out of range, set to the nearest allowed",
                     fixed, fixed == 1 ? " was" : "s were");
        *err = buf;
    }
    return true;
}

} // namespace paramfile
