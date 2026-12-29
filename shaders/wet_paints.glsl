// Wet paint: the twelve paint recipes, ported from the prototype's media.js.
//
// Each paint is compiled on its own: the engine defines WET_PAINT (its index
// in src/wetpaint.cpp's table) and one stage macro:
//   WET_BACK  : Mat medium() for the ground, evaluated at every pixel (px)
//   WET_TOP   : Mat medium() laid over the finished strokes (cracked glaze)
//   WET_PLACE : void place(), per stroke: size (hs), angle (ang), keep, colour
//   WET_FRAG  : Mat medium(), what one stroke leaves at a fragment
// In FRAG: s 0..1 along the stroke, v -1..1 across, W half width px,
// D distance travelled px, vC stroke colour, vR four randoms.
// Sizes are in 1/1400 of the long side (uS), so a look holds at any resolution.

// ---------------------------------------------------------------- 0 impasto
#if WET_PAINT == 0
#ifdef WET_BACK
Mat medium() { Mat m = m0(src(px, 18.) * .85); m.h = linen(px) * 1.1 * uS; m.gl = .25; return m; }
#endif
#ifdef WET_PLACE
void place() {
    float d = detail(pos);
    if (uLay > .5 && d < .1 * uLay * uLay * uDet * (.6 + .8 * r.w)) keep = 0.;
    hs = vec2(sz * (2.8 + 3.6 * r.y), sz * (.8 + .35 * r.z)); ang += (r.x - .5) * .5;
}
#endif
#ifdef WET_FRAG
Mat medium() {
    float b = bristle(1.7 * uS), k = clump();
    float e = (1. - abs(v) - .16 * vn(vec2(D / W * 1.3, vR.w * 70. + sign(v) * 5.))) * W;
    float dry = smoothstep(.55, 1., s) * (.75 - .5 * uK);
    float a = smoothstep(0., 1.4 * uS, e) * smoothstep(0., 2.5 * uS, (1. - s) * vS.x * 2. - W * (.9 * b * b + .5 * v * v))
            * smoothstep(0., 2. * uS, D - W * (.7 * k + .45 * v * v)) * smoothstep(dry - .12, dry + .1, b * .65 + k * .45);
    vec3 c = mix(vC, dragged(.3), .42 * (1. - s * .5)); c = tint(c, .17) * (.93 + .15 * (b - .5) + .1 * (k - .4));
    float lip = exp(-pow((1. - s) * vS.x * 2. / W - .75, 2.) * 9.) * .55, side = smoothstep(.55, .9, abs(v)) * .35;
    Mat m = m0(c); m.a = a; m.h = W * (.1 + .3 * uK) * (.35 + .95 * b * (.6 + .4 * k) + lip + side); m.lv = .82; m.gl = .55 + .2 * b; m.an = .3; return m;
}
#endif
#endif

// ---------------------------------------------------------------- 1 swirling oil
#if WET_PAINT == 1
#ifdef WET_BACK
Mat medium() { Mat m = m0(src(px, 14.) * .62); m.h = linen(px) * 1. * uS; return m; }
#endif
#ifdef WET_PLACE
void place() {
    float d = detail(pos);
    if (uLay > 1.5 && d < .4 * uDet + .25 * r.w) keep = 0.;
    hs = vec2(sz * (7. + 8. * r.y) * mix(1., .5, d), sz * (.8 + .3 * r.z));
}
#endif
#ifdef WET_FRAG
Mat medium() {
    float b = bristle(1.9 * uS), k = clump();
    float tp = min(1., min(s, 1. - s) * vS.x * 2. / (W * 1.6)); float wd = sqrt(clamp(tp, 0., 1.));
    float e = (wd - abs(v) - .12 * vn(vec2(D / W, vR.w * 70. + sign(v) * 5.))) * W; float a = smoothstep(0., 1.4 * uS, e); float o = v / max(wd, .05);
    float sp = (vR.x - .5) * .34; vec3 c = mix(vC, src(px, W * .8), .3); c = c * (1. + sp) + vec3(.05, .015, -.06) * sp * 1.5; c *= .92 + .2 * (b - .4);
    Mat m = m0(c); m.a = a; m.h = W * (.18 + .5 * uK) * (sqrt(max(0., 1. - o * o)) * .8 + .45 * b); m.lv = .9; m.gl = .55; m.an = .3; return m;
}
#endif
#endif

// ---------------------------------------------------------------- 2 palette knife
#if WET_PAINT == 2
#ifdef WET_BACK
Mat medium() { Mat m = m0(src(px, 24.) * .8); m.h = linen(px) * 1.2 * uS; return m; }
#endif
#ifdef WET_PLACE
void place() {
    float d = detail(pos);
    if (uLay > .5 && d < .12 * uLay * uLay * uDet * (.5 + r.w)) keep = 0.;
    hs = vec2(sz * (1.1 + 1.5 * r.y), sz * (.6 + .65 * r.z)); ang += (r.x - .5) * .75 + (r.w > .72 ? 1.4 : 0.);
}
#endif
#ifdef WET_FRAG
Mat medium() {
    float sk = (vR.x - .5) * .7; float s2 = s + v * sk * W / vS.x * .5; float L = vS.x * 2.; float n = vn(vec2(v * 5. + vR.y * 60., 3.));
    float e = min((1. - abs(v)) * W, min(s2 * L, (1. - s2) * L - W * .35 * n)) - (vn(vec2(D, v * W) * .14 / uS + vR.xy * 50.) - .5) * 2.2 * uS;
    float st = vn(vec2((v + vR.x * 40.) * W / (1.3 * uS), D / (W * 9.))) * .55 + vn(vec2((v + vR.z * 40.) * W / (5. * uS), D / (W * 6.))) * .45;
    float skip = smoothstep(.45, 1., s2) * (.62 - .25 * vR.w);
    float a = smoothstep(0., 1.2 * uS, e) * smoothstep(skip - .08, skip + .06, st * .75 + vn(vec2(D, v * W) * .09 / uS + vR.zw * 60.) * .4 + linen(px) * .14 - .08);
    vec2 w = vec2(vn(vec2(v * 4. + vR.y * 30., s * 1.6)), 0.); vec3 pick = src(vP0 + vN0 * (v + (w.x - .5) * .5) * W * 1.25, W * .22);
    float mx = smoothstep(.35, .65, vn(vec2(v * 6. + vR.w * 80., s * 2.2 + vR.x * 9.))); vec3 c = mix(vC, pick, uK * (.35 + .65 * mx) * (1. - .45 * s)); c = tint(c, .15) * (.96 + .09 * st);
    float ridge = smoothstep(4.5 * uS, 1. * uS, abs((1. - v * sign(vR.y - .5)) * W - 2.5 * uS)) * .7 + smoothstep(6. * uS, 1. * uS, abs((1. - s2) * L - W * .35 * n - 3. * uS)) * .9;
    Mat m = m0(c); m.a = a; m.h = uS * (2.6 + 3.2 * vR.z) * (.8 + v * sign(vR.y - .5) * .35) + ridge * uS * 3.4 + st * uS * .65; m.lv = .93; m.gl = .72; m.an = .2; return m;
}
#endif
#endif

// ---------------------------------------------------------------- 3 dry brush
#if WET_PAINT == 3
#ifdef WET_BACK
Mat medium() { vec3 c = src(px, 30.); Mat m = m0(mix(vec3(.17, .12, .09), c * .42, .6) * (.85 + .3 * paper(px * .4))); m.h = linen(px) * 2. * uS; return m; }
#endif
#ifdef WET_PLACE
void place() {
    float d = detail(pos);
    if (uLay > .5 && d < .1 * uLay * uLay * uDet * (.5 + r.w)) keep = 0.;
    hs = vec2(sz * (2.6 + 3. * r.y), sz * (.75 + .5 * r.z)); ang += (r.x - .5) * .8;
}
#endif
#ifdef WET_FRAG
Mat medium() {
    float b = bristle(1.25 * uS), k = clump(), t = linen(px);
    float load = (1. - s * .8) * (1.15 - uK * .75) - abs(v) * abs(v) * .35 - smoothstep(.12, 0., s) * .4;
    float a = smoothstep(0., .22, b * .75 + k * .45 + t * .36 - 1.12 + load * .62); vec3 c = mix(vC, dragged(.4), .25); c = tint(c, .14) * 1.04;
    Mat m = m0(c); m.a = a * .93; m.h = a * uS * (.4 + .6 * b) + t * uS * 1.3 * (1. - .3 * a); m.lv = .5; m.gl = .18; return m;
}
#endif
#endif

// ---------------------------------------------------------------- 4 wet into wet
#if WET_PAINT == 4
#ifdef WET_BACK
Mat medium() { Mat m = m0(src(px, 16.)); m.h = linen(px) * .5 * uS; m.gl = .4; return m; }
#endif
#ifdef WET_PLACE
void place() {
    float d = detail(pos);
    if (uLay > .5 && d < .11 * uLay * uLay * uDet * (.5 + r.w)) keep = 0.;
    hs = vec2(sz * (3. + 3.5 * r.y), sz * (.8 + .4 * r.z)); ang += (r.x - .5) * .35;
}
#endif
#ifdef WET_FRAG
Mat medium() {
    float b = bristle(2.1 * uS), k = clump();
    float soft = smoothstep(0., .55, 1. - abs(v) - .15 * k) * smoothstep(0., .16, s) * smoothstep(0., .42, 1. - s);
    vec3 c = mix(vC, dragged(.22), uK * (1. - .35 * s)); c = tint(c, .09) * (.97 + .07 * (b - .5));
    Mat m = m0(c); m.a = soft * (.5 + .42 * b); m.h = W * .085 * (.3 + 1.1 * b * k * 2.) * soft; m.lv = .55; m.gl = .8; m.an = .35; return m;
}
#endif
#endif

// ---------------------------------------------------------------- 5 gouache
#if WET_PAINT == 5
#ifdef WET_BACK
Mat medium() { Mat m = m0(src(px, 24.)); m.h = paper(px) * 1.2 * uS; return m; }
#endif
#ifdef WET_PLACE
void place() {
    float d = detail(pos);
    if (uLay > .5 && d < .1 * uLay * uLay * uDet * (.6 + .5 * r.w) - .15 * step(3.5, uLay)) keep = 0.;
    hs = vec2(sz * (2. + 2.4 * r.y), sz * (.85 + .4 * r.z)); ang += (r.x - .5) * .3;
    float k = lum(col); col *= mix(1., (floor(k * 8.) + .5) / 8. / max(k, .06), .55);
}
#endif
#ifdef WET_FRAG
Mat medium() {
    float b = bristle(1.5 * uS), k = clump(), p = paper(px);
    float e = min((1. - abs(v) - .1 * vn(vec2(D / W * 1.6, vR.w * 70. + sign(v) * 5.))) * W, min(D, (1. - s) * vS.x * 2.) - W * .22 * b);
    float dry = smoothstep(.7, 1., s) * .5 * uK; float a = smoothstep(0., 1.3 * uS, e) * smoothstep(dry - .1, dry + .08, b * .6 + p * .5);
    vec3 c = tint(vC, .045); c *= 1. + uK * .22 * (b - .5) + .05 * (p - .5); c = mix(c, c * .9, smoothstep(3.5 * uS, .5 * uS, e) * .6); c = mix(c, vec3(dot(c, vec3(.33))), .04) * .96 + .025;
    Mat m = m0(c); m.a = a * .96; m.h = uS * (.35 + .4 * b * uK) + p * uS * .5; m.lv = .6; m.gl = .02; return m;
}
#endif
#endif

// ---------------------------------------------------------------- 6 divided dabs
#if WET_PAINT == 6
#ifdef WET_BACK
Mat medium() { vec3 c = src(px, 14.); Mat m = m0(mix(c, vec3(.86, .8, .68), .35)); m.h = linen(px) * 1.3 * uS; return m; }
#endif
#ifdef WET_PLACE
void place() {
    float d = detail(pos);
    if (uLay > 1.5 && d < .4 * uDet + .2 * r.w) keep = 0.;
    if (uLay < .5 && d > .75) keep = 0.;
    hs = vec2(sz * (1.15 + .8 * r.y), sz * (.75 + .25 * r.z)); ang += (r.x - .5) * .6;
    float a = r.w * 6.2832; vec3 off = vec3(cos(a), cos(a - 2.094), cos(a + 2.094));
    float room = min(1., 4. * lum(col) * (1.05 - lum(col)) + .12); col = clamp(col + off * uK * .19 * room, 0., 1.);
}
#endif
#ifdef WET_FRAG
Mat medium() {
    float b = bristle(1.8 * uS), x = s * 2. - 1.;
    float rr = x * x * x * x + v * v + .22 * (vn(vec2(atan(v, x) * 1.6, vR.x * 60.)) - .5); float a = smoothstep(1., 1. - 2.6 * uS / W, rr);
    vec3 c = vC * (.93 + .16 * (b - .4)); Mat m = m0(c); m.a = a; m.h = W * .42 * (sqrt(max(0., 1. - rr)) * .75 + .4 * b + smoothstep(.55, .95, s) * .3); m.lv = .75; m.gl = .5; return m;
}
#endif
#endif

// ---------------------------------------------------------------- 7 egg tempera
#if WET_PAINT == 7
#ifdef WET_BACK
Mat medium() { float p = paper(px * .6); vec3 c = src(px, 9.); Mat m = m0(mix(c, vec3(.93, .9, .82), .22) * (.97 + .05 * p)); m.h = p * .5 * uS; return m; }
#endif
#ifdef WET_PLACE
void place() {
    float d = detail(pos);
    hs = vec2(sz * (12. + 14. * r.y) * mix(1., .5, d * uDet), max(sz * .62, .7)); ang += (r.x - .5) * .22 + (r.w < uK ? 1.1 : 0.);
    col = src(pos, 2.); float t = r.z - .5; col = clamp(col * (1. + t * .6) + vec3(.05, .02, -.05) * t, 0., 1.);
}
#endif
#ifdef WET_FRAG
Mat medium() {
    float a = (1. - v * v) * smoothstep(0., .2, s) * smoothstep(0., .5, 1. - s) * (.6 + .5 * vn(vec2(D * .12 / uS, vR.x * 90.)));
    Mat m = m0(vC); m.a = a * .72; m.h = uS * .42 * a; m.lv = .2; m.gl = .3; return m;
}
#endif
#endif

// ---------------------------------------------------------------- 8 paint on glass
#if WET_PAINT == 8
#ifdef WET_BACK
Mat medium() { Mat m = m0(src(px, 12.)); m.h = uS * 2.; m.gl = .5; return m; }
#endif
#ifdef WET_PLACE
void place() {
    float d = detail(pos);
    if (uLay > .5 && d < .11 * uLay * uLay * uDet * (.5 + r.w)) keep = 0.;
    hs = vec2(sz * (3. + 4. * r.y), sz * (.85 + .3 * r.z)); ang += (r.x - .5) * .5;
}
#endif
#ifdef WET_FRAG
Mat medium() {
    float L = vS.x * 2.; float cap = min(D, L - D) / W; float wd = cap < 1. ? sqrt(max(0., 1. - (1. - cap) * (1. - cap))) : 1.; float o = abs(v) / max(wd, .02);
    float a = smoothstep(1., .76, o + .12 * vn(vec2(D / W * 2., vR.x * 50.))) * smoothstep(0., .3, s) * (1. - .5 * smoothstep(.6, 1., s));
    float pr = sin((v * W + .6 * W * vn(vec2(D / W * .4, vR.z * 60.)) + vn(vec2(D / (W * 2.), vR.y * 30.)) * W * .5) / (uS * .95));
    float groove = smoothstep(.95, .3, o); vec3 c = mix(vC, dragged(.18), .75 * (1. - .45 * s)); c = tint(c, .1);
    Mat m = m0(c); m.a = a * .9; float thin = uK * groove * (.75 + .35 * vn(vec2(v * 3. + vR.z * 20., D / W)));
    m.h = uS * (3.3 * (1. - thin) + smoothstep(.5, .85, o) * 1.1 * uK * vn(vec2(D / W * .8, vR.w * 80. + sign(v) * 3.)) * 2. + pr * .22 * groove * uK + smoothstep(.7, .95, s) * .9);
    m.lv = .85; m.gl = .6; return m;
}
#endif
#endif

// ---------------------------------------------------------------- 9 ink wash
#if WET_PAINT == 9
#ifdef WET_BACK
// One glaze's colour and contour value t at pp. The prototype took the
// contour's screen-space slope with dFdx/dFdy; a compute pass has no
// derivatives, so the caller differences t at neighbouring pixels instead.
float glazeT(vec2 pp, float w, float K, float sd, out vec3 c) {
    vec2 q = pp / uS; float B = uK * uS;
    vec2 o = (vec2(vn(q * .011 + sd), vn(q * .011 + sd + 20.)) - .5) * 80. * B + (vec2(vn(q * .05 + sd), vn(q * .05 + sd + 9.)) - .5) * 20. * B;
    c = src(pp + o * w * .09, uS * w); c = mix(c, vec3(1.), smoothstep(.62, .9, lum(c)) * .6);
    return lum(c) * K + (vn(q * .011 + sd * 3.) * .7 + vn(q * .04 + sd) * .16 + vn(q * .11 + sd) * .02) * 1.3;
}
vec3 glaze(vec3 acc, float w, float K, float sd, float st) {
    vec3 c, cx, cy;
    float t = glazeT(px, w, K, sd, c), tx = glazeT(px + vec2(1, 0), w, K, sd, cx), ty = glazeT(px + vec2(0, 1), w, K, sd, cy);
    float f = fract(t), g = length(vec2(tx - t, ty - t)) + 1e-4; g = min(g, .12);
    float dist = f / g / uS; float rim = exp(-dist / 3.6) * smoothstep(.0003, .0022, g); vec3 dens = -log(clamp(c, .03, .99));
    return acc * exp(-dens * st * (.9 + rim * 1.1 - .22 * smoothstep(0., 1., 1. - f)));
}
Mat medium() {
    float p = paper(px), gr = smoothstep(.62, .25, p); vec3 c = vec3(.97, .955, .92);
    c = glaze(c, 34., 3., 1., .34); c = glaze(c, 14., 4., 5., .36); c = glaze(c, 5., 5., 11., .34);
    float d = 1. - lum(c); c *= 1. - gr * .22 * d; c = mix(c, c * .93, smoothstep(.55, .75, fbm(px / uS * .01 + 40.)) * .5);
    Mat m = m0(c); m.h = p * 2.4 * uS; m.gl = .02; return m;
}
#endif
#ifdef WET_PLACE
void place() {
    vec3 a = src(pos, 3.), b = src(pos, 26.); float k = lum(b) - lum(a);
    if (k < .075 + .05 * r.w) keep = 0.;
    hs = vec2(sz * (5. + 6. * r.y), sz * clamp(k * 4., .2, 1.)); col = a * a * .9;
}
#endif
#ifdef WET_FRAG
Mat medium() {
    float tp = pow(max(0., sin(3.1416 * pow(s, .7))), .6); float b = bristle(1.2 * uS), p = paper(px);
    float a = smoothstep(0., 1.5 * uS + W * .25, (tp - abs(v)) * W) * smoothstep(.1, .5, b + .9 - s * .75 - p * .35);
    Mat m = m0(vC); m.a = a * .62; m.h = p * 2.4 * uS * m.a; m.lv = 1.; m.gl = .05; return m;
}
#endif
#endif

// ---------------------------------------------------------------- 10 flung enamel
#if WET_PAINT == 10
#ifdef WET_BACK
Mat medium() { float t = linen(px); vec3 c = mix(vec3(.8, .74, .62), src(px, 30.), .72) * (.86 + .2 * t); Mat m = m0(c); m.h = t * 1.8 * uS; return m; }
#endif
#ifdef WET_PLACE
void place() {
    float d = detail(pos);
    if (uLay > 3.5) { hs = vec2(sz * (.25 + 2.2 * pow(r.y, 5.))); clip_ = 9.5; trace = 0.; return; }
    if (uLay > 1.5 && d < .3 * uDet * (uLay - 1.) * r.w * 1.6) keep = 0.;
    hs = vec2(sz * (13. + 20. * r.y) * mix(1., .4, d * uDet), sz * (.8 + .7 * r.z * r.z)); ang += (r.x - .5) * (.5 + uK * 2.6);
    trace = mix(.75, .12, uK); col = mix(col, col * (.55 + .95 * r.w), .7);
}
#endif
#ifdef WET_FRAG
Mat medium() {
    float a, h;
    if (vLay > 3.5) {
        vec2 q = vec2(s * 2. - 1., v); float R = length(q) * (1. + .12 * sin(atan(q.y, q.x) * 3. + vR.x * 9.));
        a = smoothstep(1., 1. - 1.5 * uS / W, R); h = W * .35 * sqrt(max(0., 1. - R * R));
    } else {
        float wd = .22 + .8 * pow(vn(vec2(D / (W * 5.) + vR.x * 60., vR.y * 60.)), 1.6);
        wd *= smoothstep(0., .05, s) * smoothstep(0., .05, 1. - s);
        float mid = (vn(vec2(D / (W * 7.), vR.z * 70.)) - .5) * 1.1 * (1. - wd);
        float o = (v - mid) / max(wd, .02); a = smoothstep(0., 1.3 * uS, (1. - abs(o)) * wd * W); h = min(W * wd * .55, uS * 3.2) * pow(max(0., 1. - o * o), .4);
    }
    Mat m = m0(tint(mix(vC, src(px, W), .2), .1)); m.a = a; m.h = h + .4 * uS; m.lv = .7; m.gl = .92; return m;
}
#endif
#endif

// ---------------------------------------------------------------- 11 cracked glaze
#if WET_PAINT == 11
#ifdef WET_BACK
Mat medium() { Mat m = m0(src(px, 8.)); m.h = paper(px * .5) * .5 * uS; m.gl = .5; return m; }
#endif
#ifdef WET_PLACE
void place() {
    float d = detail(pos);
    if (uLay > .5 && d < .07 * uLay * uLay * uDet * (.5 + r.w)) keep = 0.;
    hs = vec2(sz * (3. + 3. * r.y), sz * (.8 + .4 * r.z)); ang += (r.x - .5) * .3;
}
#endif
#ifdef WET_FRAG
Mat medium() {
    float b = bristle(1.6 * uS); float a = smoothstep(0., .8, 1. - abs(v)) * smoothstep(0., .25, s) * smoothstep(0., .45, 1. - s);
    Mat m = m0(tint(mix(vC, src(px, W * .35), .35), .05)); m.a = a * .7; m.h = uS * .45 * b * a; m.lv = .5; m.gl = .72; return m;
}
#endif
#ifdef WET_TOP
float crack(vec2 q, float w) {
    vec2 g = floor(q); float a = 9., b = 9.; vec2 A = vec2(0), B = vec2(0);
    for (int y = -1; y <= 1; y++) for (int x = -1; x <= 1; x++) {
        vec2 o = g + vec2(x, y), z = o + .12 + .76 * hp(o + 90.).xy; float d = length(q - z);
        if (d < a) { b = a; B = A; a = d; A = z; } else if (d < b) { b = d; B = z; }
    }
    float e = dot((A + B) * .5 - q, normalize(B - A)); return e / w;
}
Mat medium() {
    vec2 q = px / uS; vec2 wv = vec2(fbm(q * .035), fbm(q * .035 + 30.)) * 22. + vec2(vn(q * .22), vn(q * .22 + 8.)) * 2.6;
    float zone = smoothstep(.3, .62, fbm(q * .004 + 3.) + uK * .35 - .08);
    float e1 = crack((q + wv) / vec2(74., 55.), 1. / 64.), e2 = crack((q + wv * 1.4) / vec2(24., 19.) + 7., 1. / 21.);
    float w1 = .3 + .85 * uK, a = smoothstep(w1 + .6, w1 - .4, e1) * smoothstep(0., .3, uK + .1), b = smoothstep(.8, .05, e2) * zone * step(.12, uK);
    float cup = (exp(-e1 / 5.) * .9 + exp(-e2 / 2.6) * .45 * zone) * uK; float k = max(a * .9, b * .5);
    Mat m = m0(src(px, 6.) * .28 + vec3(.05, .035, .015)); m.a = k; m.h = -uS * .2; m.lv = 1.; m.gl = .05;
    if (k < .02) { m.c = src(px, 3.); m.a = .02; m.h = cup * uS * 55.; m.lv = 0.; m.gl = .7; }
    return m;
}
#endif
#endif
