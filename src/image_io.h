#pragma once
#include <cstdio>
#include <string>
#include <vector>

// Still-image loading shared by the GUI, the CLI and the batch jobs, so they
// all see the same pixels.
//
// Four things stb_image alone gets wrong for photos:
//  - EXIF orientation. Phones store a portrait shot landscape with a
//    rotate tag; stb ignores it, so the painting came out sideways.
//  - Size. The pipeline holds ~120 bytes of GPU memory per pixel (two dozen
//    full-size RGBA16F targets), so a 48 MP phone photo wants ~6 GB and fails
//    as a black canvas or a driver reset. Larger images are scaled down to a
//    budget, and the caller is told.
//  - Transparency. Alpha is dropped by compositing over white, so the
//    colour hidden under transparent pixels is never painted.
//  - Unicode paths on Windows. The file is opened as UTF-16 there and decoded
//    from memory, so `C:\Users\José\...` opens.
namespace imageio {

// Long side and total pixel budget for a source image.
constexpr int    kMaxSide   = 8192;
constexpr double kMaxPixels = 24.0e6;

struct Image {
    std::vector<unsigned char> rgba;   // w*h*4, top row first
    int w = 0, h = 0;
    int fileW = 0, fileH = 0;          // as stored, before orientation and scaling
    int orientation = 1;               // EXIF 1..8; 1 = as stored
    bool downscaled = false;
    bool flattened = false;            // had transparency, now laid on white
};

// False with `err` set if the file cannot be read or decoded.
bool load(const std::string& path, Image* out, std::string* err);

// One line for the status bar when the image was changed on the way in
// ("rotated", "scaled down from 9000x6000"), empty otherwise.
std::string describeAdjustments(const Image& img);

// fopen with a UTF-8 path on every platform.
FILE* openFile(const std::string& path, const char* mode);

} // namespace imageio
