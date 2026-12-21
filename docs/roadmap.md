# Paintify roadmap

Compiled December 2026 from a survey of FotoSketcher (the main inspiration), commercial painters (Dynamic Auto-Painter, Studio Artist, Corel Painter, AKVIS, Topaz, JixiPix, Rebelle, mobile apps, video plugins), open-source tools and research (G'MIC, Krita, MyPaint, Kyprianidis, Kang, Im2Oil, spectral.js and others), and an audit of this codebase. Effort: S under a week, M one to three weeks, L more.

## Where Paintify already wins

- **Video.** FotoSketcher has none. Only Studio Artist and RE:Vision Video Gogh attempt stroke-level coherence; everyone else boils. This is the moat, lead with it.
- **Live GPU preview.** FotoSketcher, DAP and AKVIS are apply-and-wait, and slow above 5000 px.
- **Stroke-level control.** Radii, spacing, path length, curvature, ETF, relaxation, bristle physics. Competitors expose about five macro sliders.
- **Lit impasto, supports, varnish, cracks** already in the style layer.
- **CLI and headless jobs.** No competitor documents one.

The gap is the opposite side: approachability (presets, gallery, undo), local control (masks), non-painting media (ink, pencil), and output polish (print size, frames, signature).

## Tier 1: quick wins (S each)

| # | Feature | Why | How |
|---|---|---|---|
| 1 | **Ship the 23 full looks as one-click presets** | `styles.cpp` already holds 23 complete era recipes (palettes, grounds, washes, halftone, bokashi, facets, contours). Since the brush-only change only their mark fields are used. This is a style list on the scale of FotoSketcher's, for free | A "Looks" list beside the brush picker that calls `styles::apply` with the whole recipe; keep "Brush only" as today's behaviour. Needs the keyed `.sbr` format (Cleanup, item 1) first so saved looks survive changes |
| 2 | **Undo/redo + history strip** | Every competitor has it; Paintify has none (the Mac Edit menu shows it greyed out) | `TuningParams`, `RenderConfig` and `StyleParams` are plain structs: push a copy on slider release into a ring buffer, Ctrl+Z / Ctrl+Shift+Z, keep the viewport. A strip of 64 px thumbnails from a mip readback |
| 3 | **Watch-it-paint timelapse export** (MP4, GIF, 9:16) | The most shareable output in this category (DAP, Procreate, PaintSnap, the "Painted" app). Near free here | Strokes are already drawn coarse to fine in chunks. For output frame k, draw the first k·N/F instances per layer through the existing writer, with an ease-in and an end hold. A "stop here" slider gives an unfinished-painting still |
| 4 | **Seed and variations** | FotoSketcher users asked for a seed until 4.70 added one. `st.seed` is written but no shader reads it | Fold the seed into `brushHash` and `frameSalt`. "Variations" renders four 256 px proxies with seed +1..+4; click to adopt |
| 5 | **Strength / mix with photo** | VSCO, Prisma and Photoshop all have it; the fastest way to tame a look | One final composite in `post.comp`: lerp toward the source, with Normal, Multiply, Screen, Overlay |
| 6 | **Palette from a reference image** | "Paint my photo with Monet's colours". `palette[16]` and `palettePull` already exist with no UI to fill them | k-means in Lab on a 128 px copy of a dropped image, written into the palette slots, saved in the look |
| 7 | **FDoG ink contours over the painting** | FotoSketcher's "Painted illustration" and "Comic book". Paintify already computes Kang 2007 ETF, and FDoG is its companion | One pass in `post.comp`: contour strength, line weight, ink colour, multiplied over the result |
| 8 | **Remember state** | Export folder, backdrop, last look and window size are forgotten on every launch | `prefs.json` beside the ImGui ini, read on launch, written on change |
| 9 | **Paint on 2s/3s + boil control** | Loving Vincent was 12 paintings a second; Spider-Verse animates on 2s. Holding frames reads as hand-made, and boil is a look, not just a bug | Video motion: "Paint every 1/2/3 frames" (hold frames in the writer) and "Boil" (re-salt `frameSalt` every N frames) |
| 10 | **Trim in/out + frame stepping** | Every NLE; today the whole clip is always exported | I/O markers on the scrub bar, `-ss`/`-t` on reader and audio input, arrow keys step one frame |
| 11 | **Codec choice in the GUI** (H.264, H.265, ProRes, PNG sequence; NVENC/VideoToolbox when present) | Today the encoder is CLI-only and the GUI tells users to use flags | Export tab: Format and Encoder rows. `media::Writer` already switches by extension |

## Tier 2: features that change what Paintify is (M)

| # | Feature | Why | How |
|---|---|---|---|
| 12 | **Look gallery with live thumbnails + favourites** | FotoSketcher's 4.80 headline (Ctrl+G), but rendered on *your* image instead of a canned parrot. Paintify can do this in milliseconds per look | Render each look at 256 px into a cached grid, one tile per frame. Favourites in prefs. "Surprise me" perturbs a whitelisted set of sliders within safe ranges |
| 13 | **Detail mask brush + auto subject/face detail** | The top table-stakes feature across DAP, Painter, Topaz, AKVIS, BeCasso: fine strokes on faces, loose background | An R8 mask scaling each layer's threshold in `error.comp` and dropping fine seeds in `seeds.comp`. Auto fill from macOS Vision (saliency, faces, no model to ship) or YuNet (MIT) on Windows. For video, advect the mask with the existing LK flow |
| 14 | **Painted stroke-direction guides** | DAP v8 and AKVIS Stroke Direction; lets a user make hair, water and sky flow the way they want | User polylines splatted into an RG16F field with falloff, blended with ETF before `trace.comp` |
| 15 | **Drawing family: pencil, ballpoint, crosshatch, sanguine, engraving** | FotoSketcher's bread and butter, and Paintify has none of it | Same engine: luminance-only error, 1 to 3 ink palette, thin rigger tip, ETF-aligned hatching per tone band on a paper support. XDoG for line work, Lu-Xu-Jia 2012 for pencil tone |
| 16 | **Anisotropic Kuwahara** | Replaces the square Kuwahara behind flat, print and watercolour grounds; no blocky artifacts, stable on video | Kyprianidis 2009/2010 with polynomial weights; the structure tensor already exists. Reference: AcerolaFX (MIT) |
| 17 | **Print-size export** (2x, 3x, 4x, 300 ppi presets, 16-bit TIFF) | Printing and gifting are FotoSketcher's core use; print shops want TIFF. Paintify's strokes are resolution independent | Upsample the source, scale radii, spacing, ETF radius and every pixel-valued brush knob (revive `styles::autoScale`), tile with overlap past the texture limit |
| 18 | **Frames, signature, watermark painted through the impasto** | FotoSketcher 4.50, Brushstroke Pro. A signature that catches the relief light reads as painted, not stamped | Final composite: 9-slice frames, text via the ImGui font rasterizer, PNG logo; feed the alpha into the height field so the finish lights it |
| 19 | **Spectral pigment mixing** for pickup, smear and glazes | Yellow over blue goes green instead of grey; overlaps read as paint | spectral.js ships an MIT `spectral.glsl`. Do **not** use Mixbox (CC BY-NC) |
| 20 | **Macro sliders, 50 = as designed** | FotoSketcher wins on approachability with about five sliders per effect | Detail, Size, Colour, Relief, Texture on top, each mapped onto existing knobs; the technical panel stays below |
| 21 | **HEIC, WebP, TIFF input; Display P3 to sRGB** | HEIC is the iPhone default and stb cannot read it | ImageIO on macOS, WIC on Windows, behind the stb path in `image_io.cpp` |
| 22 | **Flicker meter** (`--flicker-report`) | Turns "is the video steadier?" into a number and a CI guard | Warping error between consecutive painted frames using the flow already computed |

## Tier 3: big bets (L)

| # | Feature | Why | How |
|---|---|---|---|
| 23 | **Strokes as persistent objects for video** | The "Loving Vincent" look: strokes that ride the motion and stay crisp, instead of a carried image that slowly softens. Nobody ships this well | Hays and Essa 2004, Lu et al. 2010: keep the stroke pool across frames, move control points along the flow, fade strokes in and out, re-raster each frame |
| 24 | **Depth-aware painting** | Larger, looser strokes far away, aerial perspective, strokes that stop at depth edges. Not found in any commercial product | Depth Anything V2 **Small** (Apache) or MiDaS (MIT) through ONNX Runtime, into a depth texture that biases radii, thresholds and colour |
| 25 | **Keyframed looks over a clip** | "Starts as a photo, ends as a Van Gogh"; Studio Artist and Luma do it | Keyframe diamonds on the scrub bar storing parameter structs; lerp floats, step enums; temporal coherence still runs |
| 26 | **OFX plugin** (Resolve, Nuke, Vegas, Natron) | Where video people actually work; AKVIS and Boris FX sell into it | Factor `pipeline.cpp` into a library with a headless context; random-access renders fall back to non-temporal or cache by frame |
| 27 | **Real-stroke library** (FotoSketcher's Van Gogh 2) | Marks cut from scans of real paintings | CC0 museum scans (Rijksmuseum, Art Institute of Chicago, NGA), stamped along the traced path, height feeding impasto |
| 28 | **Live webcam mode** | A strong demo and a streaming use | Camera frames through ffmpeg (avfoundation, dshow) into the realtime video path |

## Cleanup still open

1. **Keyed `.sbr` style fields.** The style block is 129 raw floats in struct order; the loader now salvages the common prefix, but any reorder silently scrambles saved looks. Move to `style.<field> value` lines from one field table, write `version 2`, keep reading v1. Do this before item 1.
2. **Split `main.cpp`** (3,000 lines, mostly lambdas capturing `main()` locals). Step one moves the free functions out (CLI parsing, CLI runners, source loading, canvas view), about 700 lines, no behaviour change. Step two turns the interactive part into an `App` class.
3. **Mac:** an unsaved-look prompt on quit, and skipping frames when the window is occluded (export can stall on `nextDrawable`); a link-time pipeline probe so a broken stroke shader fails reload instead of silently drawing nothing.
4. **Windows:** no console window for the GUI, a VERSIONINFO resource.
5. **Deterministic seed compaction.** Atomic appends can order seeds, and so stroke draw order, differently between runs and GPUs (about 0.3% of pixels per the architecture notes), so "same painting every time" is close but not exact. A prefix scan makes it exact and makes golden-image tests possible.
6. **Inverted controls.** "Detail" (higher means fewer strokes) and "Repaint sensitivity" read backwards.
7. **Release flow.** Every push to `main` rebuilds and clobbers the assets of the existing `v0.3.0` release. Release on `v*` tags instead.
8. **No LICENSE file.** The repo is all-rights-reserved by default. Nothing bundled blocks a permissive licence.

## Licence notes for porting

Safe to port code from: AcerolaFX, painty, spectral.js, MNPR, Magic-Pencil, wet-paint-flow, impasto (MIT); libmypaint (ISC); Im2Oil (CC0); ebsynth (public domain); Depth Anything V2 Small, SAM 2 (Apache-2.0). Algorithm only, do not copy code: G'MIC, GIMP, Krita, Blender, Kyprianidis flowabs (GPL family). Do not ship: Mixbox, Depth Anything Base/Large, flockaroo shaders (non-commercial).
