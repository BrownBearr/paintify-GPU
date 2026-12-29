# Wet paint

Wet paint is Paintify's second renderer. Strokes paint the picture with
brush marks; Wet paint turns it into physical paint: marks with thickness,
lit by one light, with every area pulled back to the source's own colour.
Choose it with the **Strokes | Wet paint** switch at the top of the Look tab,
or `--wet <paint>` on the command line.

![The twelve paints](media/wet-paints.jpg)

## The twelve paints

| id | Paint | Knob |
|---|---|---|
| impasto | Impasto | Paint load |
| swirl | Swirling oil | Paint load |
| knife | Palette knife | Smear |
| dry | Dry brush | Dryness |
| wet | Wet into wet | Drag |
| gouache | Gouache | Streaks |
| dabs | Divided dabs | Colour split |
| tempera | Egg tempera | Cross hatch |
| glass | Paint on glass | Finger pressure |
| wash | Ink wash | Bleed |
| fling | Flung enamel | Wildness |
| glaze | Cracked glaze | Age |

`paintify --list-wet` prints them with a line about each.

## Controls

| Control | CLI | |
|---|---|---|
| Stroke size | `--wet-size` | 1 is the paint's own size |
| Fine strokes | `--wet-detail` | smaller strokes where the picture has detail |
| Follow image | `--wet-follow` | 1 follows the picture's shapes; 0 lays every stroke on one diagonal |
| (knob) | `--wet-knob` | the paint's own control, see the table |
| Thickness | `--wet-thickness` | relief |
| Wet shine | `--wet-shine` | gloss |
| Hold true colour | `--wet-hold-colour` | pulls each area back to the source colour |
| Second paint | `--wet-second <paint>` | a second paint for part of the picture |
| Where | `--wet-mask 0..4` | shadows, cool, quiet, greyer, left |
| How much | `--wet-cut` | share of the picture the second paint takes |
| Hand wobble | `--wet-wobble` | video: how much strokes move between repaints |
| Repaint every | `--wet-hold <n>` | video: 2 animates on twos |

Settings are kept per paint, and a saved look (`.sbr`) carries all of them.
Video, batch and image sequences work as with strokes.

## How it works

`src/wetpaint.cpp`, `shaders/wet_*`.

1. **Flow.** A structure tensor of the source at 480 px on the long side,
   blurred at two scales and blended (`wet_prep.comp`). Flat areas get a
   faint noise field rather than one fixed direction.
2. **Ground.** Each paint lays its ground (canvas, paper, panel) into three
   relief targets: colour and coverage; thickness, stroke direction and
   levelling; gloss, translucency and sheen (`wet_field.comp`).
3. **Strokes.** Layers from big to small, each an instanced grid visited
   with a stride coprime to its size so strokes land in a shuffled order.
   Each stroke walks the flow field and stops at edges
   (`wet_mark.vert/.frag`, one variant per paint from `wet_paints.glsl`).
4. **Second paint** (optional), mixed by the chosen mask.
5. **Light.** One light over the relief, then the colour hold, tone and
   dither (`wet_light.comp`), written top row first into an RGBA8 texture
   that preview, export and video read.

Full-screen passes are compute shaders and strokes are indirect draws, so
Wet paint stays inside the GL subset the Metal backend implements.
