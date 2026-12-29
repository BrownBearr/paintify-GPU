#version 460 core

// Wet paint strokes (prototype: markV). One instance per stroke, a strip of
// 2 * (uSeg + 1) vertices along it. Strokes sit on a jittered grid whose
// visiting order is a coprime stride, so each layer is shuffled. From its
// centre a stroke walks the flow both ways, can't turn sharply mid stroke,
// and stops where the source colour drifts too far from its own.
#include "wet_common.glsl"

uniform ivec2 uGrid;
uniform float uLay, uNL, uM, uTrace, uClip, uMin;
uniform int uSeg;
uniform uint uP;

flat out vec4 vR;
flat out vec3 vC;
flat out vec2 vS, vP0, vN0;
flat out float vLay;
out vec2 vL, vT;

vec4 r = vec4(0); vec2 pos = vec2(0), hs = vec2(0);
float ang = 0., keep = 1., sz = 1., trace = 0., clip_ = 0.; vec3 col = vec3(0);

// The next heading. A hand cannot turn 90 degrees mid stroke, so sharp seams
// in the flow are ridden straight over.
vec2 turn(vec2 p, vec2 d, mat2 o) {
    vec2 g = o * (rot(fang(p)) * vec2(1, 0));
    float k = dot(g, d);
    if (k < 0.) { g = -g; k = -k; }
    return normalize(mix(d, g, trace * smoothstep(.72, .97, k)));
}

#define WET_PLACE
#include "wet_paints.glsl"

void main() {
    uint n = uint(uGrid.x * uGrid.y);
    int id = int((uint(gl_InstanceID) * uP) % n);
    r = hi(id, int(uLay) * 13 + 3);
    vec4 j = hi(id, int(uTick) + 91), q = hi(id, int(uLay) + 57);
    pos = (vec2(id % uGrid.x, id / uGrid.x) + q.xy) / vec2(uGrid) * uR * 1.06 - uR * .03;
    pos += (j.xy - .5) * uBoil * uU * 1.6;
    sz = uU * uM;
    float a0 = fang(pos);
    ang = a0 + (j.z - .5) * uBoil * .7;
    keep = 1.; hs = vec2(sz * 4., sz); trace = uTrace; clip_ = uClip; col = src(pos, sz * 1.2);
    place();
    if (keep < .5) { gl_Position = vec4(9, 9, 9, 1); return; }

    mat2 o = rot(ang - a0);
    vec2 d0 = rot(ang) * vec2(1, 0);
    float lim[2]; lim[0] = hs.x; lim[1] = hs.x;
    if (clip_ < 9.) for (int k = 0; k < 2; k++) {
        vec2 p = pos, d = k == 0 ? -d0 : d0; float st = hs.x / 8.;
        for (int i = 1; i <= 8; i++) {
            if (trace > 0.) d = turn(p, d, o);
            p += d * st;
            if (i > 1 && distance(src(p, hs.y), col) > clip_) { lim[k] = st * (float(i) - .6); break; }
        }
    }
    if (lim[0] + lim[1] < hs.y * uMin) { gl_Position = vec4(9, 9, 9, 1); return; }

    int row = gl_VertexID >> 1;
    float u = float(row) / float(uSeg), v = float(gl_VertexID & 1) * 2. - 1.;
    float t = mix(-lim[0], lim[1], u);
    vec2 p = pos, d = t < 0. ? -d0 : d0, s0 = pos, ds = -d0;
    if (trace > 0.) {
        // Every vertex walks the same fixed steps, so neighbouring vertices
        // agree on the path and the ribbon never folds over itself.
        float st = hs.x / 8.;
        for (int i = 0; i < 8; i++) {
            float k = min(st, abs(t) - float(i) * st);
            if (k > 0.) { d = turn(p, d, o); p += d * k; }
            k = min(st, lim[0] - float(i) * st);
            if (k > 0.) { ds = turn(s0, ds, o); s0 += ds * k; }
        }
    } else { p += d * abs(t); s0 += ds * lim[0]; }
    if (t < 0.) d = -d;
    ds = -ds;
    vT = d; vL = vec2(u, v); vS = vec2((lim[0] + lim[1]) * .5, hs.y); vR = r; vC = col;
    vP0 = s0; vN0 = vec2(-ds.y, ds.x); vLay = uLay;
    gl_Position = vec4((p + vec2(-d.y, d.x) * v * hs.y) / uR * 2. - 1., 0, 1);
}
