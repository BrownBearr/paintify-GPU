#version 460 core

// Wet paint strokes (prototype: markF): what one stroke leaves behind, into
// the three relief targets, blended ONE / ONE_MINUS_SRC_ALPHA.
#define WET_GOUT
#include "wet_common.glsl"

flat in vec4 vR;
flat in vec3 vC;
flat in vec2 vS, vP0, vN0;
flat in float vLay;
in vec2 vL, vT;

layout(location = 0) out vec4 f0;
layout(location = 1) out vec4 f1;
layout(location = 2) out vec4 f2;

vec2 px = vec2(0);
// s: 0..1 along the stroke, v: -1..1 across it, W: half width px, D: distance travelled px
float s = 0., v = 0., W = 1., D = 0.;
float bristle(float per) { float n = W / per; return vn(vec2((v + vR.x * 37.) * n, D / (W * 5.) + vR.y * 9.)) * .6 + vn(vec2((v + vR.y * 53.) * n * 2.3, D / (W * 2.6))) * .4; }
float clump() { return vn(vec2((v + vR.z * 31.) * 2.6, D / (W * 4.) + vR.x * 40.)); }
vec3 dragged(float w) { return src(vP0 + vN0 * v * W, W * w); }   // what the bristle picked up where it landed
vec3 tint(vec3 c, float a) { return c * (1. + (vR.y - .5) * a) + (vR.zxw - .5) * a * .16; }

#define WET_FRAG
#include "wet_paints.glsl"

void main() {
    px = gl_FragCoord.xy; s = vL.x; v = vL.y; W = vS.y; D = s * vS.x * 2.;
    Mat m = medium();
    m.t = normalize(vT);
    if (m.a < .004) discard;
    put(m);
    f0 = o0; f1 = o1; f2 = o2;
}
