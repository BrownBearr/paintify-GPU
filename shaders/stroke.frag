#version 460 core

#include "common.glsl"
#include "style.glsl"

// Brush tiles, one array layer per (radius index, variant). Generated on the
// host by a direct port of brush-texture.js `makeBrushTile`, so the bristle
// profile, the along-stroke value noise and the edge boost are the same
// content the web version modulates coverage with.
layout(binding = 4) uniform sampler2DArray uBrush;
// brushkit brush model only.
layout(binding = 7) uniform sampler2D uTooth;   // support micro-relief, 0..1
layout(binding = 8) uniform sampler2D uSnap;    // canvas as it stood before this layer
// Stamp brushes (mark 8): whole brushstroke images, (coverage, paint height).
layout(binding = 9) uniform sampler2DArray uStamp;

in vec3  vColor;
in float vNorm;
in float vArcPx;
flat in float vREff;
flat in float vRadius;
flat in float vTotalLen;
flat in float vOpacity;
flat in uint  vTexHash;
in float vHw;
in vec2  vTang;

layout(location = 0) out vec4 fragColor;
// Height. .r is the paint deposited; .a is how much of the relief underneath
// this fragment levels (brushkit's `flatten`). The host blends attachment 1
// with (ONE, ONE) for the web model, where .a is 0, and with
// (ONE, ONE_MINUS_SRC_ALPHA) for the brushkit model.
layout(location = 1) out vec4 fragHeight;

const float BRUSH_TW = 64.0;
const float BRUSH_TH = 48.0;   // allocated rows; TEX_ROWS of them are in use

// ---------------------------------------------------------------------------
// The web model: worker.js renderStrokeSolid + the brush tile.
// ---------------------------------------------------------------------------
void webBrush() {
    // Coverage, matching worker.js `cov = rEff - dist + 0.5` clamped to 0..1.
    // Perpendicular distance is |vNorm| * vREff because the ribbon edges are
    // at |vNorm| == 1 by construction. Overshoot past either end turns the
    // flat tip into a round cap, which is what `drawCircle` does on the ends
    // of the web's mask.
    float perp = abs(vNorm) * vREff;
    float over = max(0.0, max(-vArcPx, vArcPx - vTotalLen));
    float dist = sqrt(perp * perp + over * over);
    float cov = clamp(vREff - dist + 0.5, 0.0, 1.0);
    if (cov <= 0.0) discard;

    // Brush texture: u tiles along arc length, v is the signed across-width
    // offset. uScale puts one tile repeat every max(16, radius*4) px, the same
    // rule renderStrokeSolid applies before it walks the segments.
    if (TEX_STRENGTH > 0.0) {
        float uOff  = float((vTexHash >> 3) & 63u);
        float layer = TEX_LAYER_BASE + float(vTexHash & 7u);
        float rows  = max(TEX_ROWS, 2.0);

        float tu = fract((vArcPx * TEX_USCALE + uOff) / BRUSH_TW);
        float row = clamp(vNorm * 0.5 + 0.5, 0.0, 1.0) * (rows - 1.0);
        float tv = (row + 0.5) / BRUSH_TH;

        float tile = texture(uBrush, vec3(tu, tv, layer)).r;
        cov *= (1.0 - TEX_STRENGTH) + TEX_STRENGTH * tile;
    }

    // Dry brush: worker.js fades opacity per segment along the stroke. The
    // ribbon has no segments to fade, so the same ramp is applied continuously
    // over arc length, which is the limit of that loop as segments shrink.
    float op = vOpacity;
    if (DRY_BRUSH > 0.0) {
        op *= max(0.0, 1.0 - DRY_BRUSH * clamp(vArcPx / max(vTotalLen, 1e-6), 0.0, 1.0));
    }

    float a = min(1.0, cov * op);
    if (a < 0.002 && IMPASTO_STR <= 0.0) discard;

    fragColor  = vec4(vColor * a, a);        // premultiplied
    // Height accumulates the *pre-opacity* coverage, additively, exactly as
    // `heightBuf[...] += mv * impastoStrength`.
    fragHeight = vec4(cov * IMPASTO_STR, 0.0, 0.0, 0.0);
}

// ---------------------------------------------------------------------------
// The brushkit model: a port of brushkit/stroke.py, extended by the mark
// library. Every quality of the mark is a function of (u, v): u along the
// stroke, v across it (|v| = 1 at the nominal edge). The ribbon already carries
// both, which is why this port fits.
//
// Mark 0 (bristle) is brushkit's brush and is unchanged when variety, spatter
// and wobble are 0. The other marks are separate generators: they share the
// stroke's colour, length, taper and caps, and replace how paint is laid
// inside that envelope.
// ---------------------------------------------------------------------------

// Droplets flung off the stroke, mostly near its sides and toward its end.
// Stroke-space Worley cells; returns coverage of the nearest droplet.
float spatterCov(float spc, float d, float hw, float L, uint s) {
    float cell = max(hw * 0.75, 1.5);
    uint id; vec2 fp;
    vec2 f = worley(vec2(spc, d) / cell, s + 211u, id, fp);
    float fv = abs(fp.y * cell) / max(hw, 0.3);      // droplet's |v|
    float fu = clamp(fp.x * cell / max(L, 1.0), 0.0, 1.0);
    // denser just outside the edge and toward the lift-off
    float zone = smoothstep(0.7, 1.05, fv) * (1.0 - smoothstep(1.05, 1.0 + ST_SPATTER * 2.2, fv));
    float p = ST_SPATTER * zone * (0.35 + 0.65 * fu);
    if (float(id & 1023u) / 1023.0 > p) return 0.0;
    float r = ST_SPATTER_SIZE * hw * (0.4 + 0.9 * float((id >> 10) & 255u) / 255.0) / cell;
    return clamp((r - f.x) * cell / 0.6 + 0.5, 0.0, 1.0);
}

vec3 shiftLabHue(vec3 c, float dL, float dHue) {
    vec3 lab = rgb2lab(c);
    lab.x = clamp(lab.x + dL, 2.0, 98.0);
    float ca = cos(dHue * 6.2831853), sa = sin(dHue * 6.2831853);
    lab.yz = mat2(ca, sa, -sa, ca) * lab.yz;
    return lab2rgb(lab);
}

void brushkitBrushModel() {
    int mark = strokeMark(vTexHash);
    vec4 var = strokeVariation(vTexHash);

    // per-layer brush role
    vec4 LA = layerA(), LB = layerB();
    float impasto = ST_IMPASTO * LA.x;
    float dryout = clamp(ST_DRYOUT + LA.y, 0.0, 1.0);
    float edgeSoft = max(ST_EDGE_SOFT * LA.z, 0.3);
    float dryTooth = clamp(ST_DRYTOOTH + LB.w, 0.0, 1.0);
    float edgeRough = max(ST_EDGE_ROUGH * (1.0 + 0.8 * var.z), 0.0);
    float B = ST_BRISTLES * (1.0 + 0.5 * var.z);
    float detail = clamp(ST_MARK_DETAIL, 0.0, 1.0);

    float hw = max(vHw, 0.3);
    float W = 2.0 * max(vRadius * ST_WIDTH_SCALE * LB.x, 0.3);
    float L = max(vTotalLen, 1e-3);
    float v = vNorm;
    float d = v * hw;                                  // signed px across
    float spc = clamp(vArcPx, 0.0, L);
    float u = spc / L;
    uint s = vTexHash * 2654435761u + 0x9e37u;
    vec2 off = vec2(float(vTexHash & 1023u), float((vTexHash >> 5) & 1023u)) * 0.731;

    // --- mark-specific envelope tweaks --------------------------------------
    if (mark == MARK_NIB)   { edgeSoft = min(edgeSoft, 0.45); edgeRough *= 0.25; B = 0.0; }
    if (mark == MARK_KNIFE) { edgeSoft = min(edgeSoft, 0.35); edgeRough *= 0.4;  B = 0.0; }
    if (mark == MARK_WASH)  { B = min(B, 3.0); }
    if (mark == MARK_STAMP) { B = 0.0; }

    // --- bristle comb across the brush ------------------------------------
    float dens = 1.0, shade = 0.0, jag = 0.5;
    vec3 cj = vec3(0.0);
    if (B > 0.5) {
        float x = (clamp(v, -1.3, 1.3) * 0.5 + 0.5) * B;
        float n1 = vnoise(vec2(x, 0.37), s);
        float n2 = vnoise(vec2(x * 0.37 + 11.0, 0.73), s + 7u);
        dens = clamp(1.0 - ST_CLUMP * (0.5 - 0.5 * n2) * 1.3 + 0.2 * n1, 0.0, 1.25);
        shade = vnoise(vec2(x, 5.1), s + 3u);
        jag = 0.5 + 0.5 * vnoise(vec2(x, 21.0), s + 5u);
        cj = vec3(vnoise(vec2(x, 9.0), s + 11u), vnoise(vec2(x, 13.0), s + 13u),
                  vnoise(vec2(x, 17.0), s + 17u));
    }

    // --- shape: body, caps, ragged edges -----------------------------------
    float capFrac = ST_CAP_FRAC;
    bool square = false;
    int tip = int(ST_TIP + 0.5);
    if (mark == MARK_KNIFE) tip = 4;
    if (mark == MARK_NIB) { tip = 0; capFrac = 0.35; }
    if (capFrac < 0.0) {
        if (tip == 1)      { capFrac = 0.08; square = true; }   // flat
        else if (tip == 2)   capFrac = 0.75;                     // filbert
        else if (tip == 4) { capFrac = 0.03; square = true; }    // knife
        else if (tip == 5) { capFrac = 0.15; square = true; }    // fan
        else                 capFrac = 1.0;                      // round, rigger
    } else {
        square = (tip == 1 || tip == 4 || tip == 5);
    }
    float over = max(-vArcPx, vArcPx - L);
    if (mark == MARK_KNIFE) {
        // A knife lifts off at an angle: the end edge is skewed across the blade.
        float skew = (vArcPx > L ? 1.0 : -1.0) * 0.55 * ((vTexHash & 2u) != 0u ? 1.0 : -1.0);
        over += skew * d;
    }
    bool beyond = over > 0.0;
    float jagAmt = ST_END_JAG * (jag - 0.5) * (square ? 1.0 : 0.5);
    float capLen = hw * max(capFrac + jagAmt, 0.04);
    float on = beyond ? over / capLen : 0.0;
    float av = abs(v);
    float q = beyond ? (square ? max(av, on) : sqrt(av * av + on * on)) : av;
    if (edgeRough > 0.0) {
        float side = (v >= 0.0) ? 1.0 : -1.0;
        float er = 0.7 * gnoise(vec2(spc / (W * 0.9) + off.x, side * 3.1 + off.y), s + 31u)
                 + 0.3 * gnoise(vec2(spc / (W * 0.22) + off.x * 1.3, side * 5.7 + off.y), s + 37u);
        q -= edgeRough * er;
    }
    if (mark == MARK_WASH || mark == MARK_SPONGE) {
        // big, slow wandering outline: a pool of water or a torn sponge edge
        q -= (mark == MARK_WASH ? 0.22 : 0.3) * fbm(vec2(vArcPx, d) / (W * 0.7) + off, 3, s + 61u);
    }
    float shape = clamp((1.0 - q) * hw / edgeSoft + 0.5, 0.0, 1.0);

    float spat = (ST_SPATTER > 0.0) ? spatterCov(vArcPx, d, hw, L, s) : 0.0;
    bool freeShape = (mark == MARK_STIPPLE || mark == MARK_STAMP);   // they make their own outline
    if (shape < 0.003 && spat < 0.003 && !freeShape) discard;

    // --- paint: bristles, load, dry brush ----------------------------------
    float loadU = clamp(ST_LOAD * (1.0 - dryout * pow(u, 1.3)), 0.0, 1.0);
    float streak = (ST_STREAK > 0.0)
        ? gnoise(vec2(spc / (W * ST_STREAK_LEN) + off.x * 0.7, v * max(B, 4.0) * 0.3 + off.y * 0.7), s + 41u)
        : 0.0;
    float tex = 1.0 - ST_BALPHA * (1.0 - clamp(dens, 0.0, 1.0));
    if (ST_STREAK > 0.0) tex *= clamp(1.0 + ST_STREAK * streak, 0.0, 1.0);
    if (dryTooth > 0.0 || ST_LOAD < 0.999 || dryout > 0.0) {
        float tooth = texelFetch(uTooth, ivec2(gl_FragCoord.xy), 0).r;
        float req = (1.0 - loadU) + dryTooth * (0.55 - tooth);
        float val = 0.6 * clamp(dens, 0.0, 1.2) + 0.2 + 0.2 * streak;
        tex *= smoothstep(req - 0.12, req + 0.12, val);
    }

    vec3 col = vColor;
    float relief = -1.0;        // < 0: the bristle relief model below
    float opMul = 1.0 + 0.25 * var.w;
    float pickupAdd = 0.0;
    vec3 under = vec3(0.0);
    bool needUnder = ST_PICKUP > 0.0 || mark == MARK_KNIFE || mark == MARK_WASH;
    if (needUnder) under = texelFetch(uSnap, ivec2(gl_FragCoord.xy), 0).rgb;

    if (mark == MARK_NIB) {
        // Ink from a broad nib: solid, hard-edged, pooling darker along the
        // rims and where the pen first touched; hairlines go dry and broken.
        tex = 1.0;
        float thin = 1.0 - clamp(hw / max(vRadius * ST_WIDTH_SCALE * LB.x, 0.3), 0.0, 1.0);
        float dry = gnoise(vec2(spc / (W * 0.8) + off.x, v * 2.0), s + 71u);
        tex *= mix(1.0, smoothstep(-0.5, 0.3, dry + 0.6 - thin), thin * (1.0 - ST_LOAD * 0.5));
        float pool = 0.16 * smoothstep(0.55, 1.0, av) + 0.2 * exp(-spc / max(W * 0.6, 1.0));
        col *= 1.0 - pool;
        relief = 0.12;
    } else if (mark == MARK_DOUBLE) {
        // Double-loaded brush: two paints side by side on one brush, mixing
        // only where the bristles drag them into each other.
        float sgn = ((vTexHash & 4u) != 0u) ? 1.0 : -1.0;
        float k = ST_LOAD_SHIFT * 40.0 * sgn;
        vec3 cA = shiftLabHue(vColor, -0.45 * k, -0.45 * ST_LOAD_HUE);
        vec3 cB = shiftLabHue(vColor, 0.55 * k, 0.55 * ST_LOAD_HUE);
        float split = 0.3 * gnoise(vec2(spc / (W * 2.5) + off.x, 0.5), s + 73u)
                    + 0.18 * (dens - 1.0) + 0.12 * streak;
        float t = smoothstep(-0.28, 0.28, v - split);
        col = mix(cA, cB, t);
        col *= 1.0 + 0.5 * ST_BCONTRAST * shade * (1.0 - abs(2.0 * t - 1.0));
    } else if (mark == MARK_RAKE) {
        // Rake / fan: separated tines, each its own line with its own start,
        // end and wander; the paint under the gaps shows through.
        float K = floor(mix(3.0, 9.0, detail) * (1.0 + 0.3 * var.z) + 0.5);
        float best = 0.0, bestH = 0.0;
        float ki = floor((clamp(v, -1.0, 0.999) * 0.5 + 0.5) * K);
        for (int j = -1; j <= 1; ++j) {
            float kk = ki + float(j);
            if (kk < 0.0 || kk >= K) continue;
            uint th = hashU(s ^ (uint(kk) * 0x9e3779b9u));
            float hA = hash01(th), hB = hash01(th ^ 0x55u), hC = hash01(th ^ 0xaau), hD = hash01(th ^ 0x3cu);
            float c = -1.0 + (kk + 0.5) * 2.0 / K + (hA - 0.5) * 0.5 / K
                    + 0.07 * gnoise(vec2(spc / (W * 1.6) + kk * 3.7, 2.0), s + 77u);
            float wk = (1.0 / K) * (0.62 + 0.35 * hB);
            float lat = (wk - abs(v - c)) * hw / max(edgeSoft * 0.6, 0.3) + 0.5;
            float t0 = hC * 0.18 * L, t1 = L - hD * 0.35 * L;
            float along = smoothstep(t0, t0 + hw * 0.5, vArcPx) * (1.0 - smoothstep(t1 - hw * 0.5, t1, vArcPx));
            float cv = clamp(lat, 0.0, 1.0) * along;
            if (cv > best) { best = cv; bestH = hB; }
        }
        // inside a tine the paint still thins in streaks
        tex = best * (0.7 + 0.3 * clamp(1.0 + streak, 0.0, 1.0)) * mix(1.0, loadU, 0.6);
        col *= 0.9 + 0.2 * bestH;
        shape = min(shape * 4.0, 1.0);    // tines draw their own edges
        relief = 1.1 * best;
    } else if (mark == MARK_SPONGE) {
        // Sponge: paint only where the foam touched. Stroke-space Worley
        // blobs, so it holds still on video.
        float pore = hw * mix(0.18, 0.6, detail);
        uint id; vec2 fp;
        vec2 f = worley(vec2(vArcPx, d) / max(pore, 0.6), s + 83u, id, fp);
        float present = (float(id & 255u) / 255.0) < (0.55 + 0.4 * ST_LOAD) ? 1.0 : 0.0;
        float blob = smoothstep(0.72, 0.38, f.x) * present;
        float film = 0.35 * smoothstep(0.1, 0.6, fbm(vec2(vArcPx, d) / (pore * 3.0), 2, s + 89u));
        tex = max(blob, film);
        col *= 0.92 + 0.16 * float((id >> 8) & 255u) / 255.0;
        relief = 0.6 * blob * (1.0 - f.x);
    } else if (mark == MARK_KNIFE) {
        // Palette knife: a planar slab. Where the blade pressed hard it
        // scraped the paint thin and dragged the wet layer underneath into
        // it; a ridge is left on the trailing edge and a lip where it lifted.
        tex = 1.0;
        float sc = gnoise(vec2(spc / (W * 5.0) + off.x, v * 3.2 + off.y), s + 81u)
                 + 0.4 * gnoise(vec2(spc / (W * 1.2) + off.y, v * 9.0), s + 85u);
        float scrape = smoothstep(0.2, 0.75, sc) * (0.4 + 0.6 * (1.0 - ST_LOAD * 0.5));
        float marble = gnoise(vec2(spc / (W * 3.0) + off.y, v * 1.5), s + 87u);
        col = mix(col, under, clamp(0.5 * scrape + 0.12 * max(marble, 0.0), 0.0, 0.85));
        tex *= 1.0 - 0.55 * scrape;
        float side = ((vTexHash & 8u) != 0u) ? 1.0 : -1.0;
        float lip = exp(-max(L - vArcPx, 0.0) / max(W * 0.3, 1.0));
        relief = 0.3 + 0.9 * smoothstep(0.5, 1.0, v * side) + 1.2 * lip - 0.25 * scrape;
    } else if (mark == MARK_STIPPLE) {
        // Stipple: the stroke becomes a chain of separate dabs, each with its
        // own size, offset and tint.
        float sp = hw * mix(0.9, 2.4, detail);
        float k0 = floor(vArcPx / sp);
        float best = 0.0, bestH = 0.0, bestDome = 0.0;
        float n = max(floor(L / sp), 0.0);
        for (int j = -1; j <= 1; ++j) {
            float kk = k0 + float(j);
            if (kk < 0.0 || kk > n) continue;
            uint th = hashU(s ^ (uint(kk) * 0x85ebca6bu));
            float hA = hash01(th), hB = hash01(th ^ 0x55u), hC = hash01(th ^ 0xaau);
            float cen = (kk + 0.5) * sp + (hA - 0.5) * sp * 0.6;
            float r = hw * (0.5 + 0.45 * hC);
            vec2 dd = vec2((vArcPx - cen) / (r * 1.3), (d - (hB - 0.5) * 0.8 * hw) / r);
            float dist = length(dd) + 0.12 * gnoise(dd * 2.2 + vec2(kk), s + 91u);
            float cv = clamp((1.0 - dist) * r / edgeSoft + 0.5, 0.0, 1.0);
            if (cv > best) { best = cv; bestH = hA; bestDome = max(1.0 - dist * dist, 0.0); }
        }
        shape = best;
        if (shape < 0.003 && spat < 0.003) discard;
        col = shiftLabHue(col, (bestH - 0.5) * 14.0, (bestH - 0.5) * 0.03);
        relief = 0.9 * bestDome;
    } else if (mark == MARK_STAMP) {
        // Stamp: one whole brushstroke image stretched over the stroke, from
        // half a width before its start to half a width past its end. Which
        // image is hashed from the stroke, so it holds still on video.
        uint hs = markSeed(vTexHash) ^ 0x5157u;
        float U = (vArcPx + hw) / (L + 2.0 * hw);
        float V = v * 0.5 + 0.5;
        // loaded images: strokes, dabs, splats, one count per byte
        int enc = int(ST_STAMP_LOADED + 0.5);
        int lc0 = enc & 255, lc1 = (enc >> 8) & 255, lc2 = (enc >> 16) & 255;
        int mask = int(ST_STAMP_MASK + 0.5) & 2047;
        if (lc0 == 0) mask &= ~256;
        if (lc1 == 0) mask &= ~512;
        if (lc2 == 0) mask &= ~1024;
        if (mask == 0) mask = 255;        // nothing loaded: the procedural set
        int pick = int(hashU(hs) % uint(bitCount(mask)));
        int fam = 0;
        for (int b = 0; b < 11; ++b) {
            if (((mask >> b) & 1) == 0) continue;
            if (pick == 0) { fam = b; break; }
            --pick;
        }
        uint hv = hashU(hs ^ 0x99u);
        float layer;
        if (fam < 8)        layer = float(fam * 4 + int(hv % 4u));
        else if (fam == 8)  layer = float(32 + int(hv % uint(max(lc0, 1))));
        else if (fam == 9)  layer = float(32 + lc0 + int(hv % uint(max(lc1, 1))));
        else                layer = float(32 + lc0 + lc1 + int(hv % uint(max(lc2, 1))));
        if (fam >= 8 && (hs & 0x20u) != 0u) U = 1.0 - U;   // scans have no set direction
        if ((hs & 0x10u) != 0u) V = 1.0 - V;           // mirror half the strokes
        vec2 st = (U < 0.0 || U > 1.0 || V < 0.0 || V > 1.0)
                ? vec2(0.0) : texture(uStamp, vec3(U, V, layer)).rg;
        shape = st.r;
        if (shape < 0.003 && spat < 0.003) discard;
        tex = 1.0;
        col *= 1.0 + ST_STAMP_SHADE * (st.y - 0.45);
        relief = ST_STAMP_RELIEF * 1.5 * st.y;
    } else if (mark == MARK_WASH) {
        // Wash: thin transparent pigment that glazes over what is below,
        // pools into a darker rim where it dries, and granulates in the tooth.
        float rimW = max(hw * mix(0.06, 0.3, detail), 0.8);
        float inside = (1.0 - q) * hw;
        float rim = exp(-pow(max(inside, 0.0) / rimW, 2.0));
        float tooth = texelFetch(uTooth, ivec2(gl_FragCoord.xy), 0).r;
        float gran = vnoise(gl_FragCoord.xy / 2.3, s + 97u) * 0.5 + (0.5 - tooth);
        tex = (0.3 + 0.45 * ST_LOAD) * (0.6 + 0.9 * rim) * clamp(0.85 + 0.35 * gran, 0.0, 1.2);
        // Glaze toward a multiply of what is below, normalised to the paint's
        // own value so layered washes deepen in hue without going muddy.
        float lu = max(luma(under), 0.2);
        vec3 glaze = clamp(col * mix(vec3(1.0), under / lu, 0.35), 0.0, 1.0);
        col = mix(col, glaze, 0.5) * (1.0 - 0.2 * rim);
        relief = 0.0;
    }

    float alphaT = max(shape * tex, spat);
    if (alphaT < 0.002) discard;
    float a = min(1.0, alphaT * vOpacity * opMul);

    // --- colour ------------------------------------------------------------
    if (mark != MARK_NIB && mark != MARK_KNIFE) {
        col *= 1.0 + ST_BCONTRAST * 0.5 * shade;
        col += ST_CJITTER * cj;
    }
    float groove = 0.0;
    if ((ST_GROOVE > 0.0 || ST_GROOVE_COLOR > 0.0) && mark == MARK_BRISTLE) {
        // fine combed lines left by individual bristles, stretched along the stroke
        groove = gnoise(vec2(d / max(ST_GROOVE_PX, 0.5) + off.x * 0.37, spc / (W * 1.4) + off.y * 0.41), s + 53u);
        col *= 1.0 + ST_GROOVE_COLOR * groove;
    }
    if (ST_PICKUP > 0.0 && mark != MARK_WASH) {
        col = mix(col, under, ST_PICKUP * (0.3 + 0.7 * u));
    }
    if (ST_SMEAR > 0.0 && mark != MARK_WASH && mark != MARK_NIB) {
        vec2 t = normalize(vTang + vec2(1e-6));
        vec3 dragged = texture(uSnap, (gl_FragCoord.xy - t * ST_SMEAR_LEN * W) / IMG_SIZE).rgb;
        col = mix(col, dragged, ST_SMEAR * (1.0 - 0.4 * u));
    }
    if (spat > shape * tex) col = vColor;          // droplets are clean paint
    col = clamp(col, 0.0, 1.0);
    fragColor = vec4(col * a, a);            // premultiplied

    // --- relief ------------------------------------------------------------
    float dep = 0.0;
    if (impasto > 0.0) {
        if (relief < 0.0) {
            float ridge = (1.0 - ST_RIDGE) * (0.55 + 0.45 * clamp(dens, 0.0, 1.2))
                        + ST_RIDGE * exp(-pow((av - 0.8) / 0.22, 2.0));
            ridge += ST_GROOVE * 0.5 * groove;
            float blob = 1.0 + ST_START_BLOB * exp(-u * L / (W * 0.8));
            dep = impasto * max(ridge, 0.0) * blob * (0.35 + 0.65 * loadU) * smoothstep(0.0, 1.0, shape);
        } else {
            dep = impasto * max(relief, 0.0) * smoothstep(0.0, 1.0, shape);
        }
        dep = max(dep, impasto * 0.6 * spat);
    }
    float flatten = (mark == MARK_WASH) ? 0.0 : ST_FLATTEN;
    fragHeight = vec4(dep * alphaT, 0.0, 0.0, clamp(flatten * alphaT, 0.0, 1.0));
}

void main() {
    if (brushkitBrush()) brushkitBrushModel();
    else webBrush();
}
