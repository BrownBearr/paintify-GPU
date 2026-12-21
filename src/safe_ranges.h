#pragma once
#include "params.h"
#include "style.h"

// Safe ranges for every value a user, a look file or the command line can set.
//
// Values reach the GPU from three places (GUI sliders, .sbr files, CLI flags)
// and only the sliders are bounded. A NaN from a hand-edited file, or one huge
// number, used to be enough to paint the frame black or hang the GPU (a 1e6
// brush width or a 1e9 radius kept every pixel of every stroke busy; on
// Windows that is a driver reset). The ranges are wider than the sliders, so
// any look that rendered before still renders the same, but narrow enough
// that no single value can stall a frame.
//
// Each call replaces NaN and infinity with the default, clamps the rest, and
// returns how many values it changed (0 for anything a slider can produce).
namespace safe {

int sanitize(TuningParams& p);
int sanitize(RenderConfig& cfg);
int sanitize(StyleParams& st);

// Longest brush radius, in pixels. Strokes are quads of about this half-width.
constexpr float kMaxRadius = 1024.f;

} // namespace safe
