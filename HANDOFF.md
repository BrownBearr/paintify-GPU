# Handoff: steadier video branch

Branch `claude/magical-hypatia-og482m` on BrownBearr/paintify-GPU. It is
`main` (with the Oct 30 UI-tearing fix) + `fix/image-follow-flow` (the
follow-image fix, which was never merged to main) + one new change that makes
video paint hold still instead of boiling.

| Commit | What |
|---|---|
| `9cd6c27` | Steadier video: temporal frames correct paint instead of rebuilding it |
| `d85f3da` | Merge of `fix/image-follow-flow` |

## 1. Get it running on your PC

### Fastest: download the CI build

Windows: open the latest **Windows** run for this branch under
[Actions](https://github.com/BrownBearr/paintify-GPU/actions?query=branch%3Aclaude%2Fmagical-hypatia-og482m),
download the `paintify-windows-x64` artifact, unzip it, unzip the
`Paintify-...-Windows-x64.zip` inside, and run `run.bat`.

Mac: same page, **macOS** run, artifact `paintify-macos-arm64` (Apple silicon)
or the Intel one. First launch: right-click the app, Open.

Video needs `ffmpeg` and `ffprobe` on PATH (Mac: `brew install ffmpeg`).

### From source

    git fetch origin claude/magical-hypatia-og482m
    git checkout claude/magical-hypatia-og482m

Windows (MSVC Build Tools, CMake 3.21+, Ninja, vcpkg in `%USERPROFILE%\vcpkg`
or `VCPKG_ROOT` set):

    tools\build.bat
    run.bat

Mac:

    tools/build_mac.sh            # build/Paintify.app

## 2. If your local brushkit copy is newer than GitHub

The video change is one self-contained commit. Bring it onto your newest code
instead of using this branch:

    git fetch origin claude/magical-hypatia-og482m
    git cherry-pick 9cd6c27

It touches only `shaders/seeds.comp`, `shaders/canvas.comp`,
`src/pipeline.cpp`, `src/pipeline.h` and a section of
`system_architecture.md`. If brushkit has moved those files, the three edits
are small enough to redo by hand; they are described in section 3. The same
change for the web version is commit `3a437c8` on the same branch name in
BrownBearr/paintify-web (it also touches `web/app.js`).

## 3. What changed and why

Measured problem: with steady strokes on, 82-94% of pixels changed on every
frame of a water clip whose source only changed 18%, and a mark lasted one
frame. Nothing was wrong on a perfectly still input (0% change); small source
changes triggered repaints, and repaints did not reproduce the same marks.

Three rules, all active only with steady strokes on (`frameDiffThreshold > 0`)
or in temporal frames. Stills and "Repaint whole frame" are unchanged.

1. **The coarsest layer must pass the error test in temporal frames**
   (`seeds.comp`, the `c.meanErr <= THRESHOLD` line). It used to always paint,
   which buried every changed cell under a coarse stroke and made the finer
   layers rebuild the detail slightly differently each frame. This is most of
   the improvement.
2. **Stroke anchors are fixed per cell** (`seeds.comp`, the `FRAME_DIFF > 0.0`
   block). The anchor used to be the cell's error argmax, which wanders when
   the error is measured against an already-painted canvas. Tile variant and
   angle jitter are hashed from the anchor, so they now stay put too.
3. **Change is measured against the source the paint was made from**
   (`canvas.comp` pass 2 writes `uRefOut`; `m_srcRefTex[2]` ping-pong in
   `pipeline.cpp`). Slow motion now builds up until it repaints instead of
   slipping under the threshold every frame. `m_prevSrcTex` stays the true
   previous frame because optical flow needs it.

Results, 640x360, 30 fps, classic brush, threshold 12:

| | River (water) before | after | Train (still camera) before | after |
|---|---|---|---|---|
| still pixels changing per frame | 82% | 1.7% | 3.8% | 0.04% |
| moving pixels changing per frame | 94% | 18% | 74% | 11% |
| median frames a mark holds | 1 | 3 | 1 | 13 |
| colour error vs source | 0.051 | 0.042 | 0.042 | 0.034 |

Known trade-off: on footage that moves everywhere (water, foliage), the
corrections land in the finer layers, so broad strokes turn into finer broken
colour over the first second, then hold.

## 4. Test it locally

Export the same clip from this build and from your previous one:

    build\paintify.exe --video clip.mp4 --out new.mp4 --temporal-diff 12
    old\paintify.exe   --video clip.mp4 --out old.mp4 --temporal-diff 12

Compare them (needs Python with numpy, and ffmpeg):

    python tools/motion_stability.py clip.mp4 old.mp4 new.mp4

Lower "still px changing" and higher "hold median" are better. Check the
follow-image fix still passes:

    tools\flow_regression.bat

Good test footage: a locked-off shot with one moving subject (tests flicker
and trails), and water or leaves (tests fine motion everywhere).

## 5. Next steps, in order of value

1. **Direction fallback in flat areas.** Where the structure tensor is weak or
   incoherent, blend stroke direction toward a smooth, screen-anchored noise
   field instead of following sensor noise. This is what painting9 does
   (`flowEnabled` path in its `computeStrokes`) and is the main remaining gap
   on water: ours holds marks 3 frames there vs its 7-8.
2. **Minimum mark lifetime.** Do not let a cell repaint again until it has
   held for N frames unless its error is large.
3. **Paint height as a top surface** (`h = mix(h, strokeH, amount)` instead of
   additive) and paper grain in the lighting normals.
4. **Skip settled tiles** in blur / features / error for speed on static shots.

## 6. Starting a local Claude Code session on this

Paste this as the first message in the repo folder (or in brushkit):

> Read HANDOFF.md. This branch adds steadier video to Paintify (commit
> 9cd6c27). Build it with tools\build.bat, export a test clip with
> `--temporal-diff 12` from this build and from main, and run
> `python tools/motion_stability.py` on both to confirm the improvement on
> my machine. Then work on next step 1 in HANDOFF.md, measuring with the same
> script before and after.
