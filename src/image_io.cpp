#include "image_io.h"

#include <stb_image.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

namespace imageio {

FILE* openFile(const std::string& path, const char* mode) {
#ifdef _WIN32
    auto widen = [](const std::string& s) {
        const int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
        std::wstring w(n > 0 ? size_t(n) : 0, L'\0');
        if (n > 0) MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, w.data(), n);
        if (!w.empty()) w.pop_back();   // the terminator MultiByteToWideChar counted
        return w;
    };
    return _wfopen(widen(path).c_str(), widen(mode).c_str());
#else
    return fopen(path.c_str(), mode);
#endif
}

namespace {

bool readAll(const std::string& path, std::vector<unsigned char>* bytes) {
    FILE* f = openFile(path, "rb");
    if (!f) return false;
    unsigned char buf[1 << 16];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) bytes->insert(bytes->end(), buf, buf + n);
    const bool ok = !ferror(f);
    fclose(f);
    return ok;
}

// EXIF Orientation (tag 0x0112) from a JPEG's APP1 segment. 1 when absent or
// unreadable. Every offset is bounds-checked: this runs on untrusted files.
int jpegOrientation(const std::vector<unsigned char>& b) {
    const size_t n = b.size();
    if (n < 4 || b[0] != 0xFF || b[1] != 0xD8) return 1;
    size_t p = 2;
    while (p + 4 <= n) {
        if (b[p] != 0xFF) return 1;
        const unsigned marker = b[p + 1];
        if (marker == 0xD8 || (marker >= 0xD0 && marker <= 0xD7)) { p += 2; continue; }
        if (marker == 0xDA || marker == 0xD9) return 1;   // image data: no EXIF before it
        const size_t len = (size_t(b[p + 2]) << 8) | b[p + 3];
        if (len < 2 || p + 2 + len > n) return 1;
        const size_t seg = p + 4, segEnd = p + 2 + len;
        if (marker == 0xE1 && segEnd - seg >= 14 &&
            b[seg] == 'E' && b[seg + 1] == 'x' && b[seg + 2] == 'i' && b[seg + 3] == 'f' &&
            b[seg + 4] == 0 && b[seg + 5] == 0) {
            const size_t t = seg + 6;                 // TIFF header
            const size_t tn = segEnd - t;
            bool le;
            if (b[t] == 'I' && b[t + 1] == 'I') le = true;
            else if (b[t] == 'M' && b[t + 1] == 'M') le = false;
            else return 1;
            auto u16 = [&](size_t o) -> unsigned {
                return le ? unsigned(b[t + o]) | (unsigned(b[t + o + 1]) << 8)
                          : (unsigned(b[t + o]) << 8) | unsigned(b[t + o + 1]);
            };
            auto u32 = [&](size_t o) -> uint32_t {
                return le ? uint32_t(u16(o)) | (uint32_t(u16(o + 2)) << 16)
                          : (uint32_t(u16(o)) << 16) | uint32_t(u16(o + 2));
            };
            const uint32_t ifd = u32(4);
            if (size_t(ifd) + 2 > tn) return 1;
            const unsigned count = u16(ifd);
            for (unsigned i = 0; i < count; ++i) {
                const size_t e = size_t(ifd) + 2 + size_t(i) * 12;
                if (e + 12 > tn) return 1;
                if (u16(e) == 0x0112) {
                    const unsigned v = u16(e + 8);
                    return (v >= 1 && v <= 8) ? int(v) : 1;
                }
            }
            return 1;
        }
        p = segEnd;
    }
    return 1;
}

// Applies EXIF orientation so the buffer is upright.
void orient(Image* img, int o) {
    if (o <= 1 || o > 8) return;
    const int w = img->w, h = img->h;
    const bool swap = o >= 5;                    // 5..8 transpose
    const int ow = swap ? h : w, oh = swap ? w : h;
    std::vector<unsigned char> out(size_t(ow) * oh * 4);
    for (int y = 0; y < oh; ++y) {
        for (int x = 0; x < ow; ++x) {
            int sx = 0, sy = 0;   // source pixel shown at (x, y)
            switch (o) {
                case 2: sx = w - 1 - x; sy = y;         break;   // mirror
                case 3: sx = w - 1 - x; sy = h - 1 - y; break;   // 180
                case 4: sx = x;         sy = h - 1 - y; break;   // flip
                case 5: sx = y;         sy = x;         break;   // transpose
                case 6: sx = y;         sy = h - 1 - x; break;   // 90 CW
                case 7: sx = w - 1 - y; sy = h - 1 - x; break;   // transverse
                case 8: sx = w - 1 - y; sy = x;         break;   // 90 CCW
            }
            const unsigned char* s = &img->rgba[(size_t(sy) * w + sx) * 4];
            unsigned char* d = &out[(size_t(y) * ow + x) * 4];
            d[0] = s[0]; d[1] = s[1]; d[2] = s[2]; d[3] = s[3];
        }
    }
    img->rgba.swap(out);
    img->w = ow;
    img->h = oh;
}

// Box filter over the exact source footprint of each target pixel: no
// aliasing at any ratio, and it is only ever a reduction.
void downscale(Image* img, int nw, int nh) {
    const int w = img->w, h = img->h;
    const double sx = double(w) / nw, sy = double(h) / nh;
    std::vector<unsigned char> out(size_t(nw) * nh * 4);
    for (int y = 0; y < nh; ++y) {
        const double y0 = y * sy, y1 = (y + 1) * sy;
        const int iy0 = int(y0), iy1 = std::min(h, int(std::ceil(y1)));
        for (int x = 0; x < nw; ++x) {
            const double x0 = x * sx, x1 = (x + 1) * sx;
            const int ix0 = int(x0), ix1 = std::min(w, int(std::ceil(x1)));
            double acc[4] = {0, 0, 0, 0}, wsum = 0.0;
            for (int yy = iy0; yy < iy1; ++yy) {
                const double wy = std::min(y1, double(yy + 1)) - std::max(y0, double(yy));
                for (int xx = ix0; xx < ix1; ++xx) {
                    const double wx = std::min(x1, double(xx + 1)) - std::max(x0, double(xx));
                    const double wgt = wx * wy;
                    const unsigned char* s = &img->rgba[(size_t(yy) * w + xx) * 4];
                    for (int c = 0; c < 4; ++c) acc[c] += wgt * s[c];
                    wsum += wgt;
                }
            }
            unsigned char* d = &out[(size_t(y) * nw + x) * 4];
            for (int c = 0; c < 4; ++c)
                d[c] = (unsigned char)std::clamp(int(acc[c] / wsum + 0.5), 0, 255);
        }
    }
    img->rgba.swap(out);
    img->w = nw;
    img->h = nh;
}

} // namespace

bool load(const std::string& path, Image* out, std::string* err) {
    *out = Image{};
    std::vector<unsigned char> bytes;
    if (!readAll(path, &bytes) || bytes.empty()) {
        if (err) *err = "could not read " + path;
        return false;
    }
    if (bytes.size() > size_t(INT32_MAX)) {
        if (err) *err = path + " is too large to decode";
        return false;
    }
    int w = 0, h = 0, comp = 0;
    unsigned char* px = stbi_load_from_memory(bytes.data(), int(bytes.size()), &w, &h, &comp, 4);
    if (!px) {
        if (err) *err = std::string("could not decode ") + path + " (" + stbi_failure_reason() + ")";
        return false;
    }
    out->rgba.assign(px, px + size_t(w) * h * 4);
    stbi_image_free(px);
    // The renderer has no use for alpha and would paint whatever colour a
    // transparent pixel happens to store (often black or magenta). Lay the
    // image on white paper instead, as printing it would.
    out->flattened = false;
    if (comp == 2 || comp == 4) {
        for (size_t i = 0, n = out->rgba.size(); i < n; i += 4) {
            const unsigned a = out->rgba[i + 3];
            if (a == 255) continue;
            for (int c = 0; c < 3; ++c)
                out->rgba[i + c] = (unsigned char)((out->rgba[i + c] * a + 255u * (255u - a) + 127u) / 255u);
            out->rgba[i + 3] = 255;
            out->flattened = true;
        }
    }
    out->w = out->fileW = w;
    out->h = out->fileH = h;

    out->orientation = jpegOrientation(bytes);
    orient(out, out->orientation);

    const double scale = std::min({1.0, double(kMaxSide) / std::max(out->w, out->h),
                                   std::sqrt(kMaxPixels / (double(out->w) * out->h))});
    if (scale < 1.0) {
        downscale(out, std::max(1, int(out->w * scale)), std::max(1, int(out->h * scale)));
        out->downscaled = true;
    }
    return true;
}

std::string describeAdjustments(const Image& img) {
    std::string s;
    if (img.orientation > 1) s = "turned upright from the camera's orientation";
    if (img.flattened) {
        if (!s.empty()) s += "; ";
        s += "transparent areas filled with white";
    }
    if (img.downscaled) {
        if (!s.empty()) s += "; ";
        s += "scaled down from " + std::to_string(img.fileW) + "x" + std::to_string(img.fileH) +
             " to " + std::to_string(img.w) + "x" + std::to_string(img.h) + " to fit GPU memory";
    }
    return s;
}

} // namespace imageio
