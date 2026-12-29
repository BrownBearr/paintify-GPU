// Wet paint: shared helpers. A port of the WebGL2 prototype's HEAD, GOUT and
// SURF blocks (docs/wet_paint.md). Everything here works in the engine's
// internal y-up pixel space: (0,0) is the bottom-left corner of the picture,
// one unit is one output pixel, and texel row 0 of every internal target is
// the bottom row. Only src() and the final show pass touch Paintify's own
// top-row-first textures, and they flip there.

uniform ivec2 uSize;     // output size in px
uniform float uS;        // max(W, H) / 1400: one "look pixel"
uniform float uU;        // the paint's unit size in px (prep: analysis scale)
uniform float uDet;      // Fine strokes
uniform float uFlow;     // Follow image: 0 = one fixed angle, 1 = the picture's flow
uniform float uK;        // the paint's own knob
uniform float uBoil;     // hand wobble
uniform float uTick;     // repaint counter, only advances when wobble is on

layout(binding = 0) uniform sampler2D tSrc;    // Paintify source, RGBA8, mipped, top row first
layout(binding = 1) uniform sampler2D tFlow;   // (axis.xy, coherence, detail), analysis size

#define uR vec2(uSize)
#define PI 3.14159265

uvec4 pcg(uvec4 v) {
    v = v * 1664525u + 1013904223u;
    v.x += v.y * v.w; v.y += v.z * v.x; v.z += v.x * v.y; v.w += v.y * v.z;
    v ^= v >> 16u;
    v.x += v.y * v.w; v.y += v.z * v.x; v.z += v.x * v.y; v.w += v.y * v.z;
    return v;
}
vec4 hi(int a, int b) { return vec4(pcg(uvec4(uint(a), uint(b), uint(a) ^ 77u, 9u))) * (1.0 / 4294967295.0); }
vec4 hp(vec2 p) { ivec2 i = ivec2(floor(p)); return hi(i.x + i.y * 7919, i.y); }
float vn(vec2 p) {
    vec2 i = floor(p), f = p - i;
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hp(i).x, hp(i + vec2(1, 0)).x, f.x), mix(hp(i + vec2(0, 1)).x, hp(i + vec2(1, 1)).x, f.x), f.y);
}
float fbm(vec2 p) { return vn(p) * .5 + vn(p * 2.03 + 7.) * .27 + vn(p * 4.1 + 3.) * .15 + vn(p * 8.3 + 1.) * .08; }
mat2 rot(float a) { float c = cos(a), s = sin(a); return mat2(c, s, -s, c); }

// The source at y-up pixel p, averaged over about w px. Paintify stores the
// source top row first, hence the flip.
vec3 src(vec2 p, float w) {
    vec2 uv = vec2(p.x, uR.y - p.y) / uR;
    return textureLod(tSrc, uv, log2(max(w * float(textureSize(tSrc, 0).x) / uR.x, 1.0))).rgb;
}

// The stroke axis at p, in doubled-angle form. Follow image blends from one
// fixed fallback axis (doubled angle 1 rad) to the picture's own flow.
vec2 ax(vec2 p) {
    vec2 f = textureLod(tFlow, p / uR, 0.0).xy;
    f = mix(vec2(cos(1.0), sin(1.0)), f, uFlow);
    return f / (length(f) + 1e-5);
}
float fang(vec2 p) { vec2 f = ax(p); return 0.5 * atan(f.y, f.x); }
float detail(vec2 p) { return textureLod(tFlow, p / uR, 0.0).w; }
float lum(vec3 c) { return dot(c, vec3(.299, .587, .114)); }
float sizeAt(float d) { return mix(1.0, mix(1.45, .5, d), uDet); }

#ifdef WET_GOUT
// What one paint leaves behind. a: how much it hides the colour below.
// lv: how much it levels the relief below. h: thickness it adds, px.
struct Mat { vec3 c; float a, h, lv; vec2 t; float an, gl, ss; };
Mat m0(vec3 c) { return Mat(c, 1., 0., 1., vec2(1, 0), 0., .1, 0.); }
vec4 o0, o1, o2;
void put(Mat m) {
    m.a = clamp(m.a, 0., 1.);
    float l = clamp(m.lv, 0., 1.) * m.a;
    o0 = vec4(m.c * m.a, m.a);
    o1 = vec4(m.h * m.a, m.t * l, l);
    o2 = vec4(m.gl * m.a, m.ss * m.a, m.an * m.a, m.a);
}

// What the paint sits on.
float linen(vec2 p) {
    vec2 q = p / (uS * 4.6);
    q += (vec2(vn(q * vec2(.21, .9)), vn(q * vec2(.9, .21) + 7.)) - .5) * .55;
    vec2 i = floor(q), f = (fract(q) - .5) * 2.;
    float w = .5 + .5 * sin(PI * (q.y + i.x)), x = .5 + .5 * sin(PI * (q.x + i.y + 1.));
    vec2 k = .78 + .44 * vec2(vn(vec2(i.x * 3.1, q.y * .3)), vn(vec2(i.y * 3.7 + 40., q.x * .3)));
    return max((1. - f.x * f.x) * w * k.x, (1. - f.y * f.y) * x * k.y);
}
float paper(vec2 p) { p /= uS; return vn(p * .16) * .4 + vn(p * .37 + 5.) * .35 + vn(p * .8 + 2.) * .25; }
#endif
