#include "wetpaint.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cctype>
#include <cstring>

namespace {

// The twelve paints, in the order of shaders/wet_paints.glsl. Settings are the
// prototype's (docs/wet_paint.md, "The 12 paints").
const WetPaintInfo kPaints[kWetPaintCount] = {
    {"impasto", "Impasto", "Stiff oil off a loaded hog brush. Bristle ridges, a lip where each stroke stops.",
     "Paint load", 11.f, .55f, .8f, 1.f, .6f, 1.f, 0.f, 13.f, 12, .9f, .2f, 1.5f,
     4, {2.3f, 1.25f, .68f, .36f}, {2.6f, 2.4f, 2.2f, 2.f}, false},
    {"swirl", "Swirling oil", "Long ropes of paint that never break the current of the picture.",
     "Paint load", 7.5f, .6f, .45f, 1.f, .6f, 1.f, 0.f, 30.f, 20, 1.f, .26f, 1.5f,
     3, {1.6f, 1.f, .6f}, {2.6f, 2.2f, 2.f}, false},
    {"knife", "Palette knife", "Slabs of paint pulled flat with steel. Clean planes, hard ridges, colour half mixed in the drag.",
     "Smear", 21.f, .5f, .9f, 1.f, .6f, 1.f, 0.f, 6.f, 3, .25f, .2f, 1.1f,
     4, {2.3f, 1.25f, .66f, .34f}, {3.f, 2.5f, 2.2f, 1.8f}, false},
    {"dry", "Dry brush", "Almost no paint on the brush. It catches the high threads of the canvas and the dark ground shows through.",
     "Dryness", 15.f, .5f, .8f, 1.f, .5f, .35f, 0.f, 13.f, 10, .8f, .24f, 1.5f,
     4, {2.f, 1.15f, .6f, .32f}, {3.2f, 3.f, 2.6f, 2.2f}, false},
    {"wet", "Wet into wet", "Alla prima. Every stroke goes into paint that is still moving, so edges melt and colours drag.",
     "Drag", 16.f, .6f, .8f, .8f, .5f, 1.f, 0.f, 14.f, 14, 1.f, .3f, 3.2f,
     4, {2.2f, 1.3f, .7f, .36f}, {3.f, 3.f, 2.6f, 2.2f}, false},
    {"gouache", "Gouache", "Flat, chalky, opaque. Few decisions, big shapes, visible overlaps and no shine at all.",
     "Streaks", 17.f, .4f, 1.f, .8f, .4f, 0.f, 0.f, 12.f, 10, .85f, .13f, 1.1f,
     5, {2.6f, 1.4f, .72f, .36f, .2f}, {3.f, 2.6f, 2.8f, 3.f, 2.f}, false},
    {"dabs", "Divided dabs", "Each colour is split into purer neighbours and set side by side. Your eye does the mixing.",
     "Colour split", 7.5f, .3f, .5f, 1.f, .9f, .8f, 0.f, 7.f, 5, .7f, 9.5f, 1.5f,
     3, {1.5f, 1.f, .66f}, {3.f, 3.f, 2.6f}, false},
    {"tempera", "Egg tempera", "It dries in seconds and cannot be blended, so form is built from thousands of fine crossed hatches.",
     "Cross hatch", 1.55f, .45f, .4f, .6f, .7f, .3f, 0.f, 60.f, 6, .8f, .2f, 1.5f,
     3, {2.f, 1.3f, 1.f}, {3.f, 3.5f, 3.5f}, false},
    {"glass", "Paint on glass", "Slow drying oil pushed around a lit pane with fingertips. Light comes through the thin parts.",
     "Finger pressure", 15.f, .55f, .9f, .8f, .75f, .8f, .75f, 11.f, 12, 1.f, .28f, 2.6f,
     4, {1.9f, 1.1f, .62f, .34f}, {3.f, 3.f, 2.6f, 2.2f}, false},
    {"wash", "Ink wash", "Coloured ink let loose on damp paper. Pools, dried edges, granulation, then a few dark strokes.",
     "Bleed", 9.f, .5f, .6f, .6f, .25f, 0.f, 0.f, 16.f, 14, 1.f, .3f, 7.f,
     2, {1.1f, .55f}, {1.8f, 2.6f}, false},
    {"fling", "Flung enamel", "House paint dripped from a stick on raw canvas. Skeins, puddles and spatter.",
     "Wildness", 5.6f, .4f, .5f, 1.f, .6f, 1.f, 0.f, 46.f, 26, .55f, .34f, 2.f,
     5, {2.4f, 1.4f, .85f, .5f, .9f}, {1.5f, 1.5f, 1.7f, 1.5f, .8f}, false},
    {"glaze", "Cracked glaze", "Thin oil glazes on panel, centuries later. The film has shrunk, split and yellowed in the cracks.",
     "Age", 11.f, .5f, .9f, .8f, .8f, .8f, 0.f, 14.f, 10, 1.f, .2f, 3.f,
     4, {1.8f, .9f, .42f, .22f}, {2.6f, 3.f, 3.f, 2.4f}, true},
};

// Shader bindings, mirrored in shaders/wet_*.
enum : GLuint { UNIT_SRC = 0, UNIT_FLOW = 1, UNIT_X = 2 };

constexpr int kSlotsPerLayer = 8;   // indirect commands reserved per painted layer
constexpr uint32_t kMaxStrokes = 62000u;

inline GLuint groups(int n) { return GLuint((n + 15) / 16); }

uint32_t gcd(uint32_t a, uint32_t b) { while (b) { uint32_t t = a % b; a = b; b = t; } return a; }

std::string lower(std::string s) {
    for (char& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

} // namespace

const WetPaintInfo& wetPaintInfo(int index) {
    return kPaints[std::clamp(index, 0, kWetPaintCount - 1)];
}

int wetPaintIndex(const std::string& idOrName) {
    const std::string k = lower(idOrName);
    for (int i = 0; i < kWetPaintCount; ++i)
        if (k == kPaints[i].id || k == lower(kPaints[i].name)) return i;
    return -1;
}

WetPaintSettings wetDefaults(int paint) {
    const WetPaintInfo& m = wetPaintInfo(paint);
    WetPaintSettings s;
    s.size = 1.f; s.detail = m.detail; s.flow = 1.f; s.knob = m.knobDefault;
    s.relief = m.relief; s.wet = m.wet; s.lock = m.lock;
    return s;
}

bool WetPaint::init(std::string* err) {
    if (!reloadShaders(err)) return false;
    m_indirect = glu::createBuffer(GL_DRAW_INDIRECT_BUFFER, GLsizeiptr(2 * kSlotsPerLayer * 16),
                                   nullptr, GL_DYNAMIC_DRAW);
    glGenVertexArrays(1, &m_vao);
    m_timer.init();
    return true;
}

void WetPaint::freeTarget(Target& t) {
    if (t.fbo) glDeleteFramebuffers(1, &t.fbo);
    glDeleteTextures(3, t.tex);
    t = Target{};
}

void WetPaint::freeTargets() {
    GLuint texs[] = {m_t0, m_t1, m_t2, m_flowTex, m_lit, m_lin, m_out};
    glDeleteTextures(7, texs);
    m_t0 = m_t1 = m_t2 = m_flowTex = m_lit = m_lin = m_out = 0;
    freeTarget(m_layer[0]); freeTarget(m_layer[1]); freeTarget(m_mix);
    if (m_outFbo) glDeleteFramebuffers(1, &m_outFbo);
    m_outFbo = 0;
}

void WetPaint::shutdown() {
    freeTargets();
    if (m_indirect) glDeleteBuffers(1, &m_indirect);
    if (m_vao) glDeleteVertexArrays(1, &m_vao);
    m_indirect = m_vao = 0;
    m_w = m_h = 0;
}

bool WetPaint::reloadShaders(std::string* err) {
    glu::Program prep, light;
    if (!prep.loadCompute("wet_prep.comp")) { if (err) *err += prep.lastError; return false; }
    if (!light.loadCompute("wet_light.comp")) { if (err) *err += light.lastError; return false; }
    if (m_prep.id) glDeleteProgram(m_prep.id);
    if (m_light.id) glDeleteProgram(m_light.id);
    m_prep = prep; m_light = light;
    for (PaintProgs& p : m_paint) {
        GLuint ids[] = {p.back.id, p.top.id, p.mark.id};
        for (GLuint id : ids) if (id) glDeleteProgram(id);
        p = PaintProgs{};
    }
    return true;
}

bool WetPaint::shadersChanged() const {
    return m_prep.sourcesChanged() || m_light.sourcesChanged();
}

WetPaint::PaintProgs& WetPaint::progs(int paint) {
    PaintProgs& p = m_paint[paint];
    if (p.tried) return p;
    p.tried = true;
    const std::string id = "#define WET_PAINT " + std::to_string(paint) + "\n";
    p.back.defines = id + "#define WET_BACK\n";
    p.mark.defines = id;
    p.ok = p.back.loadCompute("wet_field.comp") && p.mark.loadRaster("wet_mark.vert", "wet_mark.frag");
    if (p.ok && kPaints[paint].top) {
        p.top.defines = id + "#define WET_TOP\n";
        p.ok = p.top.loadCompute("wet_field.comp");
    }
    if (!p.ok) {
        m_err = std::string("Wet paint '") + kPaints[paint].id + "': " +
                p.back.lastError + p.mark.lastError + p.top.lastError;
        fprintf(stderr, "%s\n", m_err.c_str());
    }
    return p;
}

WetPaint::Target WetPaint::makeTarget() {
    Target t;
    t.tex[0] = glu::createTexture2D(m_w, m_h, GL_RGBA16F);   // colour x coverage, coverage
    t.tex[1] = glu::createTexture2D(m_w, m_h, GL_RGBA16F);   // thickness, direction, levelling
    t.tex[2] = glu::createTexture2D(m_w, m_h, GL_RGBA8);     // gloss, translucency, sheen, coverage
    glCreateFramebuffers(1, &t.fbo);
    for (int i = 0; i < 3; ++i) glNamedFramebufferTexture(t.fbo, GL_COLOR_ATTACHMENT0 + i, t.tex[i], 0);
    const GLenum bufs[3] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1, GL_COLOR_ATTACHMENT2};
    glNamedFramebufferDrawBuffers(t.fbo, 3, bufs);
    return t;
}

void WetPaint::resize(int w, int h) {
    if (w == m_w && h == m_h) return;
    freeTargets();
    m_w = w; m_h = h;
    // The form is read at 480 px on the long side, whatever the output size.
    const float ak = 480.f / float(std::max(w, h));
    m_aw = std::max(1, int(std::lround(w * ak)));
    m_ah = std::max(1, int(std::lround(h * ak)));
    m_ak = 1.f / ak;
    m_t0 = glu::createTexture2D(m_aw, m_ah, GL_RGBA16F);
    m_t1 = glu::createTexture2D(m_aw, m_ah, GL_RGBA16F);
    m_t2 = glu::createTexture2D(m_aw, m_ah, GL_RGBA16F);
    m_flowTex = glu::createTexture2D(m_aw, m_ah, GL_RGBA16F);
    m_lit = glu::createTexture2D(w, h, GL_RGBA16F, /*mips=*/true);
    m_lin = glu::createTexture2D(w, h, GL_RGBA16F, /*mips=*/true);
    m_out = glu::createTexture2D(w, h, GL_RGBA8);
    glCreateFramebuffers(1, &m_outFbo);
    glNamedFramebufferTexture(m_outFbo, GL_COLOR_ATTACHMENT0, m_out, 0);
    m_layer[0] = makeTarget();
    m_layer[1] = makeTarget();
    m_mix = makeTarget();
}

void WetPaint::setCommon(const glu::Program& pr, const WetPaintInfo& m, const WetPaintSettings& s) const {
    const float longSide = float(std::max(m_w, m_h));
    glUniform2i(pr.uniform("uSize"), m_w, m_h);
    glUniform1f(pr.uniform("uS"), longSide / 1400.f);
    glUniform1f(pr.uniform("uU"), m.unit * s.size * longSide / 1400.f);
    glUniform1f(pr.uniform("uDet"), s.detail);
    glUniform1f(pr.uniform("uFlow"), s.flow);
    glUniform1f(pr.uniform("uK"), s.knob);
    glUniform1f(pr.uniform("uTick"), m_tick);
}

void WetPaint::prepare(GLuint srcTex) {
    glu::Program& pr = m_prep;
    pr.use();
    glUniform2i(pr.uniform("uSize"), m_w, m_h);
    glBindTextureUnit(UNIT_SRC, srcTex);
    const auto pass = [&](int which, GLuint out, int w, int h) {
        glUniform1i(pr.uniform("uPass"), which);
        glBindImageTexture(0, out, 0, GL_FALSE, 0, GL_WRITE_ONLY, GL_RGBA16F);
        glDispatchCompute(groups(w), groups(h), 1);
        glMemoryBarrier(GL_TEXTURE_FETCH_BARRIER_BIT | GL_SHADER_IMAGE_ACCESS_BARRIER_BIT);
    };
    glUniform1f(pr.uniform("uU"), m_ak);
    pass(0, m_t0, m_aw, m_ah);
    const auto blur = [&](GLuint a, GLuint b, float dx, float dy) {
        glBindTextureUnit(UNIT_X, a);
        glUniform3f(pr.uniform("uD"), dx, dy, 0.f);
        pass(1, b, m_aw, m_ah);
    };
    blur(m_t0, m_t1, .7f, 0.f); blur(m_t1, m_t0, 0.f, .7f);
    blur(m_t0, m_t1, 4.f, 0.f); blur(m_t1, m_t2, 0.f, 4.f);
    glBindTextureUnit(UNIT_X, m_t0);
    glBindTextureUnit(UNIT_X + 1, m_t2);
    pass(2, m_flowTex, m_aw, m_ah);
    pass(3, m_lin, m_w, m_h);
    glGenerateTextureMipmap(m_lin);
}

void WetPaint::lay(Target& t, int paint, const WetPaintSettings& s, float boil, int slot) {
    const WetPaintInfo& m = kPaints[paint];
    PaintProgs& pp = progs(paint);
    if (!pp.ok) return;

    const auto field = [&](glu::Program& pr) {
        pr.use();
        setCommon(pr, m, s);
        glUniform1f(pr.uniform("uBoil"), boil);
        glBindTextureUnit(UNIT_SRC, m_srcTex);
        glBindTextureUnit(UNIT_FLOW, m_flowTex);
        glBindImageTexture(0, t.tex[0], 0, GL_FALSE, 0, GL_READ_WRITE, GL_RGBA16F);
        glBindImageTexture(1, t.tex[1], 0, GL_FALSE, 0, GL_READ_WRITE, GL_RGBA16F);
        glBindImageTexture(2, t.tex[2], 0, GL_FALSE, 0, GL_READ_WRITE, GL_RGBA8);
        glDispatchCompute(groups(m_w), groups(m_h), 1);
        glMemoryBarrier(GL_ALL_BARRIER_BITS);
    };
    field(pp.back);   // the ground

    // Big strokes first, small ones last, shuffled within a layer: each
    // layer visits its grid with a stride coprime to the cell count.
    const float longSide = float(std::max(m_w, m_h));
    const float unit = m.unit * s.size * longSide / 1400.f;
    struct Cmd { uint32_t count, instances, first, baseInstance; };
    Cmd cmds[kSlotsPerLayer] = {};
    uint32_t gx[kSlotsPerLayer] = {}, gy[kSlotsPerLayer] = {}, stride[kSlotsPerLayer] = {};
    const int layers = std::min(m.layers, kSlotsPerLayer);
    for (int k = 0; k < layers; ++k) {
        const float u = unit * m.layerScale[k];
        double n = double(m_w) * double(m_h) / (double(u) * u * m.area) * m.layerCover[k];
        n = std::min(n, double(kMaxStrokes));
        gx[k] = uint32_t(std::max(1L, std::lround(std::sqrt(n * m_w / m_h))));
        gy[k] = uint32_t(std::max(1L, std::lround(n / gx[k])));
        while (gx[k] * gy[k] > kMaxStrokes + 2000u) gy[k] = std::max(1u, gy[k] - 1u);
        const uint32_t N = gx[k] * gy[k];
        uint32_t p = std::max(1u, uint32_t(std::lround(N * .618)));
        while (gcd(p, N) > 1u) ++p;
        stride[k] = p;
        cmds[k] = Cmd{uint32_t(2 * (m.seg + 1)), N, 0u, 0u};
    }
    const GLintptr base = GLintptr(slot) * kSlotsPerLayer * GLintptr(sizeof(Cmd));
    glNamedBufferSubData(m_indirect, base, GLsizeiptr(sizeof(cmds)), cmds);

    glBindFramebuffer(GL_FRAMEBUFFER, t.fbo);
    glViewport(0, 0, m_w, m_h);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_SCISSOR_TEST);
    glEnable(GL_BLEND);
    for (GLuint i = 0; i < 3; ++i) glBlendFunci(i, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    pp.mark.use();
    setCommon(pp.mark, m, s);
    glUniform1f(pp.mark.uniform("uBoil"), boil);
    glUniform1f(pp.mark.uniform("uNL"), float(m.layers));
    glUniform1f(pp.mark.uniform("uTrace"), m.trace);
    glUniform1f(pp.mark.uniform("uClip"), m.clip);
    glUniform1f(pp.mark.uniform("uMin"), m.minLen);
    glUniform1i(pp.mark.uniform("uSeg"), m.seg);
    glBindTextureUnit(UNIT_SRC, m_srcTex);
    glBindTextureUnit(UNIT_FLOW, m_flowTex);
    glBindVertexArray(m_vao);
    glBindBuffer(GL_DRAW_INDIRECT_BUFFER, m_indirect);
    for (int k = 0; k < layers; ++k) {
        glUniform2i(pp.mark.uniform("uGrid"), int(gx[k]), int(gy[k]));
        glUniform1ui(pp.mark.uniform("uP"), stride[k]);
        glUniform1f(pp.mark.uniform("uLay"), float(k));
        glUniform1f(pp.mark.uniform("uM"), m.layerScale[k]);
        glDrawArraysIndirect(GL_TRIANGLE_STRIP,
                             reinterpret_cast<const void*>(base + GLintptr(k) * GLintptr(sizeof(Cmd))));
    }
    glBindBuffer(GL_DRAW_INDIRECT_BUFFER, 0);
    glDisable(GL_BLEND);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glTextureBarrier();
    glMemoryBarrier(GL_ALL_BARRIER_BITS);

    if (m.top) field(pp.top);   // a coat over the strokes
}

void WetPaint::lightImages(GLuint w0, GLuint w1, GLuint w2) const {
    glBindImageTexture(0, w0, 0, GL_FALSE, 0, GL_WRITE_ONLY, GL_RGBA16F);
    glBindImageTexture(1, w1, 0, GL_FALSE, 0, GL_WRITE_ONLY, GL_RGBA16F);
    glBindImageTexture(2, w2, 0, GL_FALSE, 0, GL_WRITE_ONLY, GL_RGBA8);
    glBindImageTexture(3, m_out, 0, GL_FALSE, 0, GL_WRITE_ONLY, GL_RGBA8);
}

void WetPaint::render(GLuint srcTex, int w, int h, const WetParams& p, bool newFrame) {
    if (w <= 0 || h <= 0 || !m_prep.id) return;
    m_timer.begin();
    resize(w, h);
    m_srcTex = srcTex;
    if (newFrame && p.boil > 0.f) m_tick += 1.f;

    const int a = std::clamp(p.paint, 0, kWetPaintCount - 1);
    const int b = (p.second >= 0 && p.second < kWetPaintCount) ? p.second : -1;
    const WetPaintSettings& sa = p.set[size_t(a)];
    prepare(srcTex);
    lay(m_layer[0], a, sa, p.boil, 0);
    Target* g = &m_layer[0];
    if (b >= 0) {
        lay(m_layer[1], b, p.set[size_t(b)], p.boil, 1);
        m_light.use();
        glUniform2i(m_light.uniform("uSize"), m_w, m_h);
        glUniform1i(m_light.uniform("uPass"), 0);
        glUniform1i(m_light.uniform("uMask"), std::clamp(p.mask, 0, 4));
        glUniform1f(m_light.uniform("uCut"), p.cut);
        glBindTextureUnit(UNIT_SRC, srcTex);
        glBindTextureUnit(UNIT_FLOW, m_flowTex);
        for (int i = 0; i < 3; ++i) {
            glBindTextureUnit(UNIT_X + i, m_layer[0].tex[i]);
            glBindTextureUnit(UNIT_X + 3 + i, m_layer[1].tex[i]);
        }
        lightImages(m_mix.tex[0], m_mix.tex[1], m_mix.tex[2]);
        glDispatchCompute(groups(m_w), groups(m_h), 1);
        glMemoryBarrier(GL_ALL_BARRIER_BITS);
        g = &m_mix;
    }

    // One light for everything.
    const float longSide = float(std::max(m_w, m_h));
    m_light.use();
    glUniform2i(m_light.uniform("uSize"), m_w, m_h);
    glUniform1f(m_light.uniform("uS"), longSide / 1400.f);
    glUniform1i(m_light.uniform("uPass"), 1);
    glUniform3f(m_light.uniform("uL"), p.lightX * m_w, p.lightY * m_h, p.lightZ * longSide);
    glUniform1f(m_light.uniform("uRel"), sa.relief);
    glUniform1f(m_light.uniform("uWet"), sa.wet);
    glUniform1f(m_light.uniform("uBack"), b >= 0 ? 0.f : kPaints[a].backLight);
    for (int i = 0; i < 3; ++i) glBindTextureUnit(UNIT_X + i, g->tex[i]);
    lightImages(m_lit, m_mix.tex[1], m_mix.tex[2]);
    glDispatchCompute(groups(m_w), groups(m_h), 1);
    glMemoryBarrier(GL_ALL_BARRIER_BITS);
    glGenerateTextureMipmap(m_lit);

    // Hold true colour, tone, and hand the picture back top row first.
    glUniform1i(m_light.uniform("uPass"), 2);
    glUniform1f(m_light.uniform("uLock"), sa.lock);
    glBindTextureUnit(UNIT_X, m_lit);
    glBindTextureUnit(UNIT_X + 1, m_lin);
    lightImages(m_mix.tex[0], m_mix.tex[1], m_mix.tex[2]);
    glDispatchCompute(groups(m_w), groups(m_h), 1);
    glMemoryBarrier(GL_ALL_BARRIER_BITS);
    m_timer.end();
}
