# Video motion

`--temporal-diff <t>` turns temporal mode on (the app's "Steady strokes").
There are two motion models, picked with `--motion` or the switch in the
Video motion panel:

- **Paint in place** (`--motion inplace`, the default). Described below.
  `--settle <n>` (the "Settle time" slider, default 24) sets how long a
  changed area keeps being repainted.
- **Classic flow** (`--motion flow`). The original model, unchanged: the
  canvas is warped along Lucas-Kanade flow (`--flow`, default 4 in the app),
  with the "Fresh paint on movement" anti-smear (`--fresh-paint`). It renders
  identically to the build before paint in place was added. See `docs/flow.md`.
  `--flow` or `--fresh-paint` on the command line select it.

`--flow-log` prints per-frame motion statistics for either model.

## Why paint in place is the default

Temporal mode used to carry the painting between frames by warping the previous
canvas along a pyramidal Lucas-Kanade flow field (`flow.comp`, `canvas.comp`
pass 3). Advecting an *image* of strokes means every surviving stroke is
resampled and bent again every frame. On anything but a clean pan the field is
noisy at occlusions and in flat areas, so paint was dragged into streaks and
swirls, which looked like spilled liquid rather than a painting.
Catmull-Rom resampling, an exact-copy fast path and the "fresh paint" knob only
slowed it down.

## The model

Adapted from Maxime Heckel's painting9 demo (r3f.maximeheckel.com/painting9),
which paints video with the same rule:

1. **Paint stays where it was put.** The previous canvas is copied in place,
   never warped.
2. **Per-pixel motion state** (`m_motionTex`, RGBA16F): `rgb` is the source
   colour the pixel was last settled against (taken from source mip 1, so codec
   grain does not count), and `a` is the frames of repaint budget left. If the
   source moves more than `frameDiffThreshold` (0..255, max channel) away from
   `rgb`, the reference snaps to the new colour and the budget refills to
   `settleFrames`. Otherwise the budget counts down. Comparing against the
   stored reference instead of last frame stops slow drift from slipping
   under the threshold.
3. **Cells by state** (`error.comp` pass 1, `seeds.comp`):
   - *changed this frame*: Hertzmann's first-layer rule applies, so a coarse
     stroke is forced over the old paint and finer layers refine as usual;
   - *settling* (budget left, or within one stroke reach of motion, measured
     on mip 4 of the state map): strokes only where the Lab error is still
     above threshold, which cleans up spill from neighbouring strokes and
     sharpens the area as it stops;
   - *settled*: no strokes at all, so still parts of a shot are bit-for-bit
     stable.

A moving subject is therefore repainted on top, the way a painter keeps
working a passage, and then left alone once it stops moving.

## Checks

Synthetic clips at 800x450, 24 fps, 72 frames, `--temporal-diff 12`.

| clip | open to strokes / frame | GPU |
|---|---|---|
| static photo + moving ball | ~11% (1% changed, 10% settling) | 8.1 ms |
| full-frame pan | ~97% | 8.0 ms |

Old (`--flow 4`) and new were compared frame by frame. The old pan smears the
field and sky into horizontal streaks, and the old ball drags a halo of red
behind it. With the new model, frame 65 of the ball clip matches a
from-scratch paint of the same source frame, apart from a slightly coarser band
along the ball's path.
