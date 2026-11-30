#include "brush_stamps.h"
#include "gl_util.h"

#include <stb_image.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>

namespace stamps {
namespace {

constexpr float PI = 3.14159265358979f;

// --- small deterministic noise kit (host side; the stamps are baked once) ---
uint32_t hashU(uint32_t x) {
    x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16;
    return x;
}
float hash01(int x, int y, uint32_t s) {
    return float(hashU(uint32_t(x) * 0x8da6b343u ^ uint32_t(y) * 0xd8163841u ^ s * 0xcb1ab31fu) & 0xffffffu) /
           16777216.f;
}
float fade(float t) { return t * t * t * (t * (t * 6.f - 15.f) + 10.f); }
// value noise in [0, 1]
float vn(float x, float y, uint32_t s) {
    const float fx = std::floor(x), fy = std::floor(y);
    const int ix = int(fx), iy = int(fy);
    const float u = fade(x - fx), v = fade(y - fy);
    const float a = hash01(ix, iy, s), b = hash01(ix + 1, iy, s);
    const float c = hash01(ix, iy + 1, s), d = hash01(ix + 1, iy + 1, s);
    return (a + (b - a) * u) + ((c + (d - c) * u) - (a + (b - a) * u)) * v;
}
float vn1(float x, uint32_t s) { return vn(x, 0.37f, s); }
float fbm(float x, float y, int oct, uint32_t s) {
    float t = 0.f, amp = 1.f, norm = 0.f;
    for (int o = 0; o < oct; ++o) {
        t += amp * vn(x, y, s + uint32_t(o) * 101u);
        norm += amp; amp *= 0.5f; x *= 2.f; y *= 2.f;
    }
    return t / norm;
}
float clamp01(float v) { return std::min(1.f, std::max(0.f, v)); }
float smooth(float e0, float e1, float x) {
    const float t = clamp01((x - e0) / (e1 - e0));
    return t * t * (3.f - 2.f * t);
}
// soft inside test, `dpx` = signed distance inside the edge in pixels
float inside(float dpx, float soft = 1.2f) { return clamp01(dpx / soft + 0.5f); }

constexpr float M = 0.05f;            // empty margin at both ends (fraction of W)
constexpr float TPX = H * 0.5f;       // pixels per unit of t (t in [-1, 1])

// Across-width bristle profile, like brush-texture.js makeBrushTile: full
// coverage minus seeded dips, so some bristles carry less paint.
void bristleProfile(float* prof, int dips, uint32_t s) {
    for (int y = 0; y < H; ++y) prof[y] = 1.f;
    for (int k = 0; k < dips; ++k) {
        const float c = hash01(k, 1, s) * H;
        const float dw = 0.7f + hash01(k, 2, s) * 2.2f;
        const float depth = 0.25f + hash01(k, 3, s) * 0.6f;
        for (int y = 0; y < H; ++y) {
            const float d = (y - c) / dw;
            prof[y] -= depth * std::exp(-d * d);
        }
    }
    for (int y = 0; y < H; ++y) prof[y] = std::min(1.1f, std::max(0.12f, prof[y]));
}

// Each family writes coverage and height for one variant.
void oilFlat(float* cov, float* hgt, uint32_t s, bool dry) {
    float prof[H];
    bristleProfile(prof, dry ? 16 : 8, s);
    for (int y = 0; y < H; ++y) {
        const float t = (y + 0.5f) / H * 2.f - 1.f;
        const float clumpEnd = vn1(y / 5.f, s + 3u);
        const float s0 = M + 0.05f * hash01(y, 7, s) + 0.04f * vn1(y / 7.f, s + 5u);
        const float s1 = 1.f - M - (dry ? 0.1f : 0.04f) - (dry ? 0.4f : 0.28f) * std::pow(clumpEnd, 1.6f)
                       - 0.06f * hash01(y, 9, s);
        for (int x = 0; x < W; ++x) {
            const float sx = (x + 0.5f) / W;
            const float edge = inside((0.9f + 0.06f * (vn1(x / 20.f, s + 11u) * 2.f - 1.f) - std::fabs(t)) * TPX);
            const float along = inside((sx - s0) * W, 2.f) * inside((s1 - sx) * W, 2.5f);
            const float n = vn(x / 18.f, y / 1.4f, s + 13u);
            const float un = clamp01((sx - s0) / std::max(s1 - s0, 0.05f));
            const float load = 1.f - (dry ? 0.85f : 0.55f) * smooth(dry ? 0.15f : 0.35f, 1.f, un);
            const float val = 0.55f * prof[y] + 0.45f * n;
            const float paint = smooth(1.f - load - 0.1f, 1.f - load + 0.1f, val);
            const float c = edge * along * paint * (dry ? 1.f : (0.8f + 0.2f * prof[y]));
            const int i = y * W + x;
            cov[i] = c;
            hgt[i] = c * clamp01(0.3f + 0.45f * prof[y] * n + (dry ? 0.f : 0.7f) * std::exp(-(sx - s0) / 0.07f));
        }
    }
}

void filbert(float* cov, float* hgt, uint32_t s) {
    float prof[H];
    bristleProfile(prof, 5, s);
    const float skew = 0.7f + 0.25f * hash01(1, 1, s);
    for (int y = 0; y < H; ++y) {
        const float t = (y + 0.5f) / H * 2.f - 1.f;
        for (int x = 0; x < W; ++x) {
            const float sn = clamp01(((x + 0.5f) / W - M) / (1.f - 2.f * M));
            // the edge wobble scales with the width, so the tips close cleanly
            const float w = 0.94f * std::pow(std::sin(PI * std::pow(sn, skew)), 0.45f)
                          * (1.f + 0.045f * (vn1(x / 15.f, s + 3u) * 2.f - 1.f));
            const float c0 = inside((w - std::fabs(t)) * TPX, 1.4f);
            const float streak = vn(x / 22.f, y / 1.6f, s + 5u);
            const float c = c0 * (0.8f + 0.2f * streak) * (0.85f + 0.15f * prof[y]);
            const float r = std::fabs(t) / std::max(w, 0.05f);
            const int i = y * W + x;
            cov[i] = c;
            hgt[i] = c * clamp01(0.75f * (1.f - r * r) + 0.25f * streak);
        }
    }
}

void splash(float* cov, float* hgt, uint32_t s) {
    const float cx = 0.47f + 0.06f * hash01(2, 2, s);
    const float rx = 0.38f + 0.06f * hash01(3, 3, s), ry = 0.74f + 0.12f * hash01(4, 4, s);
    struct Drop { float x, y, r; };
    Drop drops[7];
    for (int k = 0; k < 7; ++k) {
        const float a = hash01(k, 20, s) * 2.f * PI;
        const float rr = 1.08f + 0.25f * hash01(k, 21, s);
        drops[k] = {(cx + std::cos(a) * rx * rr) * W, (std::sin(a) * ry * rr * 0.5f + 0.5f) * H,
                    1.2f + 3.f * hash01(k, 22, s)};
    }
    for (int y = 0; y < H; ++y) {
        const float t = (y + 0.5f) / H * 2.f - 1.f;
        for (int x = 0; x < W; ++x) {
            const float sx = (x + 0.5f) / W;
            const float dx = (sx - cx) / rx, dy = t / ry;
            const float d = std::sqrt(dx * dx + dy * dy)
                          + 0.32f * (fbm(x / 24.f, y / 24.f, 3, s + 7u) - 0.5f)
                          + 0.1f * (fbm(x / 6.f, y / 6.f, 2, s + 9u) - 0.5f);
            const float body = smooth(1.f, 0.95f, d);
            const float rim = smooth(0.62f, 0.97f, d);
            const float gran = vn(x / 1.6f, y / 1.6f, s + 11u);
            const float bloom = fbm(x / 10.f, y / 10.f, 2, s + 13u);
            float c = body * (0.38f + 0.55f * rim + 0.2f * (bloom - 0.5f)) * (0.82f + 0.36f * gran);
            for (const Drop& dr : drops) {
                const float dd = std::hypot(x - dr.x, (y - dr.y) * 1.f);
                c = std::max(c, 0.75f * inside(dr.r - dd, 1.f));
            }
            const int i = y * W + x;
            cov[i] = clamp01(c);
            hgt[i] = 0.05f * cov[i];
        }
    }
}

void pastel(float* cov, float* hgt, uint32_t s) {
    for (int y = 0; y < H; ++y) {
        const float t = (y + 0.5f) / H * 2.f - 1.f;
        const float s0 = M + 0.04f * vn1(y / 6.f, s + 1u);
        const float s1 = 1.f - M - 0.08f * vn1(y / 5.f, s + 2u);
        for (int x = 0; x < W; ++x) {
            const float sx = (x + 0.5f) / W;
            const float env = inside((0.82f + 0.08f * (vn1(x / 12.f, s + 3u) * 2.f - 1.f) - std::fabs(t)) * TPX, 1.f) *
                              inside((sx - s0) * W, 1.5f) * inside((s1 - sx) * W, 1.5f);
            const float g = 0.6f * vn(x / 1.3f, y / 1.3f, s + 5u) + 0.4f * vn(x / 3.5f, y / 1.f, s + 6u);
            const float press = 0.78f - 0.25f * sx + 0.1f * (vn1(x / 30.f, s + 8u) - 0.5f);
            const float c = env * smooth(1.f - press - 0.08f, 1.f - press + 0.08f, g);
            const int i = y * W + x;
            cov[i] = c;
            hgt[i] = 0.3f * c;
        }
    }
}

void comma(float* cov, float* hgt, uint32_t s) {
    const float bend = (hash01(5, 5, s) < 0.5f ? -1.f : 1.f) * (0.15f + 0.2f * hash01(6, 6, s));
    for (int y = 0; y < H; ++y) {
        const float t = (y + 0.5f) / H * 2.f - 1.f;
        for (int x = 0; x < W; ++x) {
            const float sn = ((x + 0.5f) / W - M) / (1.f - 2.f * M);
            if (sn < 0.f || sn > 1.f) { cov[y * W + x] = hgt[y * W + x] = 0.f; continue; }
            const float tc = bend * std::sin(PI * sn);
            const float w = 0.95f * smooth(0.f, 0.12f, sn) * std::pow(1.f - sn, 0.55f);
            const float dist = std::fabs(t - tc);
            const float c0 = inside((w + 0.04f * (vn1(x / 10.f, s + 3u) - 0.5f) - dist) * TPX, 1.3f);
            const float streak = vn(x / 14.f, (t - tc) / std::max(w, 0.05f) * 7.f, s + 7u);
            const float c = c0 * (0.78f + 0.22f * streak);
            const float r = dist / std::max(w, 0.05f);
            const int i = y * W + x;
            cov[i] = c;
            hgt[i] = c * clamp01((0.35f + 0.9f * std::exp(-sn / 0.15f)) * (1.f - 0.6f * r * r) + 0.15f * streak);
        }
    }
}

void gouache(float* cov, float* hgt, uint32_t s) {
    for (int y = 0; y < H; ++y) {
        const float t = (y + 0.5f) / H * 2.f - 1.f;
        const float s0 = M + 0.015f * vn1(y / 3.f, s + 1u);
        const float s1 = 1.f - M - 0.05f * vn1(y / 4.f, s + 2u) - 0.02f * hash01(y, 3, s);
        for (int x = 0; x < W; ++x) {
            const float sx = (x + 0.5f) / W;
            const float w = 0.88f + 0.05f * (vn1(x / 30.f, s + 4u) * 2.f - 1.f) + 0.015f * (vn1(x / 5.f, s + 5u) * 2.f - 1.f);
            const float env = inside((w - std::fabs(t)) * TPX, 0.9f) * inside((sx - s0) * W, 1.f) *
                              inside((s1 - sx) * W, 1.f);
            const float streak = vn(x / 26.f, y / 2.2f, s + 6u);
            const float c = env * (0.92f + 0.08f * streak);
            const int i = y * W + x;
            cov[i] = c;
            hgt[i] = c * (0.22f + 0.12f * streak);
        }
    }
}

void hairs(float* cov, float* hgt, uint32_t s) {
    constexpr int K = 14;
    struct Hair { float base, bend, w, s0, s1; };
    Hair hs[K];
    for (int k = 0; k < K; ++k)
        hs[k] = {-0.86f + 1.72f * (k + 0.5f) / K + (hash01(k, 1, s) - 0.5f) * 0.08f,
                 (hash01(k, 2, s) - 0.5f) * 0.5f, 0.03f + 0.04f * hash01(k, 3, s),
                 M + hash01(k, 4, s) * 0.18f, 1.f - M - hash01(k, 5, s) * 0.35f};
    for (int y = 0; y < H; ++y) {
        const float t = (y + 0.5f) / H * 2.f - 1.f;
        for (int x = 0; x < W; ++x) {
            const float sx = (x + 0.5f) / W;
            float c = 0.f;
            for (int k = 0; k < K; ++k) {
                const Hair& h = hs[k];
                const float a = clamp01((sx - h.s0) / std::max(h.s1 - h.s0, 0.05f));
                const float tk = h.base + h.bend * (sx - 0.5f) * (sx - 0.5f) * 4.f
                               + 0.03f * (vn1(x / 25.f + k * 3.1f, s + 7u) - 0.5f);
                const float w = h.w * (1.f - 0.6f * a);
                const float cv = inside((w - std::fabs(t - tk)) * TPX, 0.8f) *
                                 inside((sx - h.s0) * W, 2.f) * inside((h.s1 - sx) * W, 3.f);
                c = std::max(c, cv * (0.75f + 0.25f * (1.f - a)));
            }
            const int i = y * W + x;
            cov[i] = c;
            hgt[i] = 0.6f * c;
        }
    }
}

void bake(int family, int variant, float* cov, float* hgt) {
    const uint32_t s = uint32_t(family * 1013 + variant * 7919 + 17);
    switch (family) {
        case 0: oilFlat(cov, hgt, s, false); break;
        case 1: filbert(cov, hgt, s); break;
        case 2: oilFlat(cov, hgt, s, true); break;
        case 3: splash(cov, hgt, s); break;
        case 4: pastel(cov, hgt, s); break;
        case 5: comma(cov, hgt, s); break;
        case 6: gouache(cov, hgt, s); break;
        default: hairs(cov, hgt, s); break;
    }
}

// Fits a loaded image into a W x H stamp. Coverage comes from alpha (or from
// darkness on a white scan) and is normalised, since scanned watercolour is
// often faint. The image is straightened along its principal axis -- most
// scanned strokes run at an angle -- then cropped to its ink.
bool loadImage(const std::string& path, float* cov, float* hgt) {
    int w = 0, h = 0, n = 0;
    unsigned char* px = stbi_load(path.c_str(), &w, &h, &n, 4);
    if (!px || w < 4 || h < 4) { if (px) stbi_image_free(px); return false; }
    bool hasAlpha = false;
    for (int i = 0; i < w * h && !hasAlpha; ++i) hasAlpha = px[i * 4 + 3] < 250;
    std::vector<float> c(size_t(w) * h);
    for (int i = 0; i < w * h; ++i) {
        const float r = px[i * 4] / 255.f, g = px[i * 4 + 1] / 255.f, b = px[i * 4 + 2] / 255.f;
        const float lum = 0.299f * r + 0.587f * g + 0.114f * b;
        // scans: paper is rarely pure white, so lift the floor a little
        c[size_t(i)] = hasAlpha ? px[i * 4 + 3] / 255.f : clamp01((1.f - lum - 0.06f) / 0.8f);
    }
    stbi_image_free(px);

    // normalise: the 98th percentile of the ink becomes full coverage
    std::vector<float> ink;
    ink.reserve(c.size() / 4);
    for (float v : c) if (v > 0.02f) ink.push_back(v);
    if (ink.size() < 16) return false;
    const size_t k = std::min(size_t(double(ink.size()) * 0.98), ink.size() - 1);
    std::nth_element(ink.begin(), ink.begin() + ptrdiff_t(k), ink.end());
    const float scale = 1.f / std::max(ink[k], 0.05f);
    for (float& v : c) v = clamp01(v * scale);

    // principal axis from the coverage-weighted second moments
    double m = 0, mx = 0, my = 0;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) { const double v = c[size_t(y) * w + x]; m += v; mx += v * x; my += v * y; }
    mx /= m; my /= m;
    double cxx = 0, cyy = 0, cxy = 0;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const double v = c[size_t(y) * w + x], dx = x - mx, dy = y - my;
            cxx += v * dx * dx; cyy += v * dy * dy; cxy += v * dx * dy;
        }
    const float th = 0.5f * float(std::atan2(2.0 * cxy, cxx - cyy));
    const float ux = std::cos(th), uy = std::sin(th), vx = -uy, vy = ux;

    // ink extent in the rotated frame
    float u0 = 1e9f, u1 = -1e9f, v0 = 1e9f, v1 = -1e9f;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            if (c[size_t(y) * w + x] <= 0.04f) continue;
            const float dx = float(x - mx), dy = float(y - my);
            const float pu = dx * ux + dy * uy, pv = dx * vx + dy * vy;
            u0 = std::min(u0, pu); u1 = std::max(u1, pu); v0 = std::min(v0, pv); v1 = std::max(v1, pv);
        }
    if (u1 <= u0 || v1 <= v0) return false;

    auto at = [&](int xx, int yy) {
        return (xx < 0 || yy < 0 || xx >= w || yy >= h) ? 0.f : c[size_t(yy) * w + xx];
    };
    auto sample = [&](float x, float y) {        // bilinear, zero outside
        const float fx = std::floor(x), fy = std::floor(y);
        const int ix = int(fx), iy = int(fy);
        const float ax = x - fx, ay = y - fy;
        return (at(ix, iy) * (1 - ax) + at(ix + 1, iy) * ax) * (1 - ay) +
               (at(ix, iy + 1) * (1 - ax) + at(ix + 1, iy + 1) * ax) * ay;
    };
    constexpr int PX = 6, PY = 2;      // keep a clear margin so the ends fade
    const float du = (u1 - u0) / float(W - 2 * PX), dv = (v1 - v0) / float(H - 2 * PY);
    const int nu = std::max(1, std::min(8, int(std::ceil(du))));
    const int nv = std::max(1, std::min(8, int(std::ceil(dv))));
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) {
            const int i = y * W + x;
            float acc = 0.f;
            for (int sy = 0; sy < nv; ++sy)
                for (int sx = 0; sx < nu; ++sx) {
                    // supersample the texel's footprint in the source
                    const float pu = u0 + (x - PX + (sx + 0.5f) / nu) * du;
                    const float pv = v0 + (y - PY + (sy + 0.5f) / nv) * dv;
                    acc += sample(float(mx) + pu * ux + pv * vx, float(my) + pu * uy + pv * vy);
                }
            cov[i] = acc / float(nu * nv);
            // denser ink reads as thicker paint
            hgt[i] = cov[i] * (0.35f + 0.65f * cov[i]);
        }
    return true;
}

} // namespace

const char* familyName(int f) {
    static const char* names[FAMILIES] = {"Oil flat", "Filbert", "Dry brush", "Watercolour splash",
                                          "Oil pastel", "Comma", "Gouache", "Hair / fan"};
    return (f >= 0 && f < FAMILIES) ? names[f] : "Loaded images";
}

std::string defaultDir() {
    const std::string beside = glu::resourceDir("brushes");
    if (!beside.empty()) return beside;
    const std::filesystem::path src = std::filesystem::path(SBR_ROOT_DIR) / "assets" / "brushes";
    std::error_code ec;
    return std::filesystem::exists(src, ec) ? src.string() : std::string();
}

StampArray build(const std::string& dir) {
    namespace fs = std::filesystem;
    // Loaded images come in GROUPS: files directly in `dir` and in a
    // `strokes` subfolder are group 0, `dabs` group 1, `splats` group 2.
    std::vector<std::string> files[GROUPS];
    std::error_code ec;
    auto scan = [&](const fs::path& d, int g) {
        if (!fs::is_directory(d, ec)) return;
        for (const auto& e : fs::directory_iterator(d, ec)) {
            if (!e.is_regular_file()) continue;
            std::string ext = e.path().extension().string();
            for (char& ch : ext) ch = char(std::tolower(static_cast<unsigned char>(ch)));
            if (ext == ".png" || ext == ".jpg" || ext == ".jpeg") files[g].push_back(e.path().string());
        }
    };
    if (!dir.empty()) {
        scan(dir, 0);
        for (int g = 0; g < GROUPS; ++g) scan(fs::path(dir) / groupDir(g), g);
    }
    int budget = MAX_LOADED;
    for (auto& f : files) {
        std::sort(f.begin(), f.end());
        if (f.size() > size_t(budget)) f.resize(size_t(budget));
        budget -= int(f.size());
    }

    StampArray out;
    std::vector<float> cov(size_t(W) * H), hgt(size_t(W) * H);
    auto push = [&]() {
        for (size_t i = 0; i < cov.size(); ++i) {
            out.data.push_back(clamp01(cov[i]));
            out.data.push_back(clamp01(hgt[i]));
        }
        ++out.layers;
    };
    for (int f = 0; f < FAMILIES; ++f)
        for (int v = 0; v < VARIANTS; ++v) { bake(f, v, cov.data(), hgt.data()); push(); }
    for (int g = 0; g < GROUPS; ++g)
        for (const std::string& f : files[g])
            if (loadImage(f, cov.data(), hgt.data())) {
                push();
                ++out.loaded;
                ++out.groupCount[g];
                out.loadedNames.push_back(fs::path(f).filename().string());
            }
    return out;
}

const char* groupDir(int g) {
    static const char* d[GROUPS] = {"strokes", "dabs", "splats"};
    return (g >= 0 && g < GROUPS) ? d[g] : "";
}

} // namespace stamps
