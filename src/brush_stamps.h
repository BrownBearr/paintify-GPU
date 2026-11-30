#pragma once
#include <string>
#include <vector>

// Stamp brushes: whole brushstroke *images*, stretched over a stroke's length
// and width (stroke.frag mark 8). This is the other way to make a mark: where
// the mark library builds texture from noise as the stroke is drawn, a stamp
// is one finished stroke -- bristle streaks, ragged dry end, start blob -- the
// way a scanned brushstroke looks.
//
// Layer layout of the array texture, two channels (coverage, paint height):
//   [0, FAMILIES * VARIANTS)  procedural families, VARIANTS per family
//   [FAMILIES * VARIANTS, ...) images loaded from a brushes folder, by group
// Image space: x runs along the stroke (start at x = 0), y across it.
namespace stamps {

constexpr int W = 256;
constexpr int H = 64;
constexpr int FAMILIES = 8;    // see familyName()
constexpr int VARIANTS = 4;
constexpr int MAX_LOADED = 96;
constexpr int GROUPS = 3;      // loaded image groups: strokes, dabs, splats

struct StampArray {
    std::vector<float> data;          // W * H * 2 * layers, uploaded as RG16F
    int layers = 0;
    int loaded = 0;                   // images from disk, after the procedural ones
    int groupCount[GROUPS] = {0, 0, 0};  // loaded images per group, stored in group order
    std::vector<std::string> loadedNames;
};

const char* familyName(int f);
// Subfolder of the brushes folder that holds group g.
const char* groupDir(int g);

// Procedural families, then the .png / .jpg images in `dir` and its
// strokes/, dabs/, splats/ subfolders (sorted, at most MAX_LOADED in all). An image with alpha uses alpha as coverage; one without
// is treated as a dark-on-white scan (coverage = 1 - luminance). Each image is
// straightened along its principal axis so the long side runs along the stroke.
StampArray build(const std::string& dir);

// The folder build() should read: a `brushes` folder beside the executable,
// else the source tree's assets/brushes. Empty if neither exists.
std::string defaultDir();

} // namespace stamps
