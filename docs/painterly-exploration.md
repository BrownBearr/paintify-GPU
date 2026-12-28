# Wet paint: painterly exploration

Working notes and full source for the physical paint experiments. Written so the ideas can be edited here first, then turned into a PR.

## Goal

Image or video in, something that looks physically made out. The colours of the input stay. What changes is the texture, relief, light and feel. The look should be one that mostly exists in real life, not a digital style like dithering or pixel art.

Decisions so far:

- Built from scratch. It shares no code with the existing app.
- The first round was craft media (thread, feathers, mosaic and so on). Rejected in favour of painterly styles. Kept in appendix B.
- Every look is made of marks with thickness, then lit. No look is a flat filter over the picture.
- No AI model. Everything is procedural and runs on the GPU. The aim is real time, which has not been measured.

## Where things are

| Thing | Place |
|---|---|
| Live prototype, private | https://claude.ai/artifact/Fg5MZbAXdXPKesv3toeamJ |
| Full source of the painterly version | Appendix A |
| Full source of the craft version | Appendix B |
| Render test script | Appendix C |

The prototype is WebGL2 and plain JavaScript with no build step.

## Status

| Area | State |
|---|---|
| 12 paints on stills | Rendered on three images (cat, coffee cup, butterfly) and checked by eye. Only the cup set was rendered in full after the last fixes |
| Video | Palette knife checked on a flower clip. The other 11 have not been checked on video |
| Second paint | Ran once, impasto with paint on glass in the shadows |
| Desktop and phone layout | Checked |
| Speed | Unknown. Only ever run on a software renderer, never a real GPU |
| Save picture, record video | Written, never tested |
| Cracked glaze, ink wash or any background layer when the hand wobble is on | Do not wobble. Only strokes do |

## How it works

1. **Read the form.** A structure tensor of the source (all colour channels, 480 px long side) is blurred at two scales. That gives a flow direction and a detail value for every point. Quiet areas borrow direction from the wide blur plus a little noise, so they still have a gesture.
2. **Lay strokes back to front.** Big strokes first, small ones last. Small strokes only land where the detail value is high enough. Order is shuffled inside each layer.
3. **Trace each stroke.** From its centre a stroke walks the flow both ways. It stops when the source colour drifts too far from its own, so edges stay crisp. It can't turn sharply mid stroke.
4. **Leave paint behind.** Each paint decides coverage, colour, thickness, how much it levels what is under it, gloss and grain.
5. **Blend.** Colour, relief and gloss blend with separate strengths, so a stroke can cover colour while old bristle marks still show through.
6. **Light.** One pass for all paints: soft shadows from the relief, crevice darkening, gloss with a studio reflection, bristle sheen, and optional light from behind.
7. **Hold colour.** Relief and gaps darken a picture. The last pass compares blurry versions of the painting and the source, then corrects the difference. "Hold true colour" sets the strength.

### Relief buffers

Three render targets, all blended with `ONE, ONE_MINUS_SRC_ALPHA`.

| Target | Contents |
|---|---|
| `o0` RGBA16F | colour times coverage, coverage |
| `o1` RGBA16F | thickness, stroke direction x and y, levelling |
| `o2` RGBA8 | gloss, translucency, sheen, coverage |

Thickness adds up. `lv` (levelling) decides how much of the relief below survives.

### Controls

| Control | Effect |
|---|---|
| Stroke size | Scales every layer |
| Fine strokes | How many small strokes appear, and where |
| Follow the form | 0 is one fixed angle, 1 follows the picture |
| Paint's own knob | Different per paint, see the table |
| Thickness, Wet shine | Lighting only, no strokes redrawn |
| Hold true colour | Strength of the colour correction |
| Second paint | Shadows, cool colours, quiet areas, greyer colours or left side |
| Repaint rate, Hand wobble | 8, 12 or 24 a second, and how much strokes shift each time |

Sizes are in 1/1400 of the long side, so a look holds at any resolution.

## The 12 paints

### Settings

| Paint | id | Size | Layers (scale x coverage) | Knob (default) | Fine strokes | Thickness | Shine | Colour hold | trace | clip | min |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Impasto | `impasto` | 11 | 2.3x2.6, 1.25x2.4, 0.68x2.2, 0.36x2 | Paint load (0.55) | 0.8 | 1 | 1 | 0.6 | 0.9 | 0.2 | 1.5 |
| Swirling oil | `swirl` | 7.5 | 1.6x2.6, 1x2.2, 0.6x2 | Paint load (0.6) | 0.45 | 1 | 1 | 0.6 | 1 | 0.26 | 1.5 |
| Palette knife | `knife` | 21 | 2.3x3, 1.25x2.5, 0.66x2.2, 0.34x1.8 | Smear (0.5) | 0.9 | 1 | 1 | 0.6 | 0.25 | 0.2 | 1.1 |
| Dry brush | `dry` | 15 | 2x3.2, 1.15x3, 0.6x2.6, 0.32x2.2 | Dryness (0.5) | 0.8 | 1 | 0.35 | 0.5 | 0.8 | 0.24 | 1.5 |
| Wet into wet | `wet` | 16 | 2.2x3, 1.3x3, 0.7x2.6, 0.36x2.2 | Drag (0.6) | 0.8 | 0.8 | 1 | 0.5 | 1 | 0.3 | 3.2 |
| Gouache | `gouache` | 17 | 2.6x3, 1.4x2.6, 0.72x2.8, 0.36x3, 0.2x2 | Streaks (0.4) | 1 | 0.8 | 0 | 0.4 | 0.85 | 0.13 | 1.1 |
| Divided dabs | `dabs` | 7.5 | 1.5x3, 1x3, 0.66x2.6 | Colour split (0.3) | 0.5 | 1 | 0.8 | 0.9 | 0.7 | 9.5 | 1.5 |
| Egg tempera | `tempera` | 1.55 | 2x3, 1.3x3.5, 1x3.5 | Cross hatch (0.45) | 0.4 | 0.6 | 0.3 | 0.7 | 0.8 | 0.2 | 1.5 |
| Paint on glass | `glass` | 15 | 1.9x3, 1.1x3, 0.62x2.6, 0.34x2.2 | Finger pressure (0.55) | 0.9 | 0.8 | 0.8 | 0.75 | 1 | 0.28 | 2.6 |
| Ink wash | `wash` | 9 | 1.1x1.8, 0.55x2.6 | Bleed (0.5) | 0.6 | 0.6 | 0 | 0.25 | 1 | 0.3 | 7 |
| Flung enamel | `fling` | 5.6 | 2.4x1.5, 1.4x1.5, 0.85x1.7, 0.5x1.5, 0.9x0.8 | Wildness (0.4) | 0.5 | 1 | 1 | 0.6 | 0.55 | 0.34 | 2 |
| Cracked glaze | `glaze` | 11 | 1.8x2.6, 0.9x3, 0.42x3, 0.22x2.4 | Age (0.5) | 0.9 | 0.8 | 0.8 | 0.8 | 1 | 0.2 | 3 |

`clip` is the colour drift that ends a stroke, and a high number means it never ends early. `trace` is how closely strokes bend with the flow. `min` is the shortest stroke allowed, in half widths.

### Notes on each

Verdicts are opinions from looking at renders.

| Paint | What makes it physical | Verdict | What to change next |
|---|---|---|---|
| Impasto | Bristle ridges, side ridges, a lip where the stroke stops | Strong | Let bristle count vary by brush, add a few very fat accents |
| Swirling oil | Long round ropes that follow the flow, each slightly warmer or cooler | Strong | Longer ropes in skies and flat areas |
| Palette knife | Flat tilted slabs, one hard ridge, colour half mixed in the drag | Strong | Torn ends still look a bit beaded. Fewer small slabs in busy areas |
| Dry brush | Paint only catches the high threads of the canvas over a dark ground | Good | Weave is too regular |
| Wet into wet | Soft strokes that carry the colour they landed in | Strong | True smearing between strokes (see next steps) |
| Gouache | Flat matte shapes, stepped lightness, dry edges | Good | Bigger, smarter shapes. It is blocky in fine detail |
| Divided dabs | Colour split into neighbours that average back | Weak on colour | Shifts colour the most of any paint. Split warm and cool instead of round the full wheel |
| Egg tempera | Thousands of fine crossed hatches, half transparent | Good, quiet | Needs a closer view to read. Try larger hatches by default |
| Paint on glass | Finger drags, thin in the middle, lit from behind | Most original | Fingerprints barely show. Best candidate for real video smearing |
| Ink wash | Three glazes with pooled edges and paper grain, then dark strokes | Weakest | Edges look drawn. Needs fluid simulation |
| Flung enamel | Skeins of changing width plus spatter on raw canvas | Good | Loses faces and small detail, which may be the point |
| Cracked glaze | Smooth glazes, then two sizes of crack cut into the film | Good | Cracks ignore the picture. Real ones follow paint thickness and panel grain |

## What was learned

Problems that made it look fake, and the fix:

| Problem | Fix |
|---|---|
| Strokes folding over themselves at swirl centres | Limit the turn per step. Walk every vertex along the same fixed steps |
| Scratch lines in soft paint | Drop strokes that got cut too short |
| Canvas weave looked like a maze | Proper over and under weave with wandering threads |
| Finger marks looked like sausages | Softer edges, longer drags, more carried colour, uneven ridges |
| Gouache changed hue | Step the lightness only, never each colour channel |
| Wash edges looked like cracks | Smooth, low frequency warping only |
| Dabs turned into rainbow noise | Smaller split, plus stronger colour hold |

General rules that held up:

- Relief and one shared light do more for realism than colour texture does.
- Strokes need three things at once: they follow form, stop at edges, and carry colour from where they landed.
- Uneven beats clean. Every edge, width and thickness needs some noise.
- Check at 1:1. Most fakes look fine when shrunk.

## Craft version, parked

13 media: thread painting, feather mosaic, paper quilling, smalti mosaic, beads in wax, plasticine, straw marquetry, cloisonné, needle felt, tufted rug, torn washi, combed marbling, scratchboard.

All 13 rendered on the cat. On that first render the feather, scratchboard, plasticine and marbling were the most convincing. The rug, torn paper, cloisonné, felt and quilling were weak. **The source in appendix B includes a rework of the weak ones that was never rendered**, because the direction changed first. Treat it as unproven.

Ideas there that could come back in paint:

- Weighted Voronoi cells drawn with the depth buffer, relaxed on the GPU and kept between video frames. Good for any look made of tiles or pellets.
- Cells that also compare colour, so borders follow the picture.
- Combed marbling as a paint: it is ink floated on liquid, so it fits the painterly direction.
- Scratchboard, where light areas are cut more.

## Next steps

In the order I would do them:

1. **Test on a real GPU.** Speed decides everything else. Check saving and recording at the same time.
2. **Paint that stays wet across video frames.** Keep the last frame's paint and smear it into the new one, following the motion. Start with paint on glass, then wet into wet.
3. **Fluid ink wash.** Replace the fake pooled edges with a small water and pigment simulation.
4. **Paint only what changed.** On video, repaint strokes where the picture moved and leave the rest. Closer to how painted animation is made, and less flicker.
5. **Fix divided dabs** so it respects the colour rule.
6. **More mixed paint.** Different paint for subject and background, not only shadows or quiet areas.

### Paints not built yet

- Monotype: ink rolled on a plate, wiped back with a rag, pressed once
- Encaustic: pigment in hot wax, translucent, scraped and fused
- Fresco: matte colour soaked into plaster, with day seams
- Acrylic pour: cells and lacing from thinned paint
- Oil stick or fat pastel on toothy paper
- Sponge and rag lifting, where paint is taken away
- Sgraffito: scratching through wet paint to the layer below
- Combed marbling, ported from the craft version

## Turning this into a PR

**Open question: where does it live?** The start of this work asked for something not connected to the old project. A PR needs a repo, so choose one:

- **A new repo.** The source drops in as it is.
- **The existing repo, separate folder.** Adds the web prototype beside the app without touching it.
- **The existing repo, ported into the app.** The most work. That code has not been studied for this, so check its GL version, shader setup and colour handling first.

If it is a port, a sensible split:

1. Flow field and detail map
2. Stroke tracing, layers and relief buffers, with impasto only
3. Lighting and colour hold
4. The other 11 paints, one recipe each
5. Video repaint rate and wobble
6. Second paint

Check each step by rendering the same three images and comparing at 1:1.

Things a port has to match:

- Colour is stored as sRGB and converted with a plain 2.2 power for lighting
- Float render targets with blending on 16 bit float
- The y axis points up. The source is flipped on upload
- At most 62,000 strokes per layer, so the shuffle fits in 32 bit integers

## Sources

Read as search summaries, not in full:

- [FotoSketcher](https://fotosketcher.com/) and its [Studio help](https://fotosketcher.com/FotoSketcher_Studio_Help_v450.pdf), the starting reference: pencil, ink, painting styles, custom brushes
- [Simulating Decorative Mosaics, Hausner 2001](https://history.siggraph.org/?p=116956), used for the craft cells
- [Mathematical marbling, Jaffer](https://people.csail.mit.edu/jaffer/Marbling/Mathematics), used loosely for the combed marbling
- [Mexican featherwork](https://en.wikipedia.org/wiki/Mexican_featherwork), behind the feather mosaic

Sample media: cat and coffee cup from scikit-image, flower clip from MDN. The butterfly is an OpenCV sample used for testing only and is not in the prototype. Confirm licences before committing any of them.

## Appendix A: painterly source

Put the four files in one folder with `cat.jpg`, `coffee.jpg`, `flower.mp4` and `swatches.jpg` from the prototype, and serve it with any static server. To change a look, edit its recipe in `media.js`.

<details>
<summary><code>media.js</code></summary>

~~~~js
/* The paints. back: the ground. place(): size, angle, whether a stroke is worth making. frag: what one stroke leaves behind.
   In frag: s 0..1 along the stroke, v -1..1 across, W half width px, D distance travelled px, vC stroke colour, vR 4 randoms.
   Sizes are in 1/1400 of the long side, so a look holds at any resolution. */
'use strict';
window.MEDIA = [
{ id: 'impasto', name: 'Impasto', note: 'Stiff oil off a loaded hog brush. Bristle ridges, a lip where each stroke stops.',
  unit: 11, knob: ['Paint load', .55], detail: .8, relief: 1, lock: .6, wet: 1, area: 13, seg: 12, trace: .9, clip: .2,
  layers: [{ m: 2.3, cov: 2.6 }, { m: 1.25, cov: 2.4 }, { m: .68, cov: 2.2 }, { m: .36, cov: 2 }],
  back: `Mat medium(){Mat m=m0(src(px,18.)*.85);m.h=linen(px)*1.1*uS;m.gl=.25;return m;}`,
  place: `void place(){float d=detail(pos);if(uLay>.5&&d<.1*uLay*uLay*uDet*(.6+.8*r.w))keep=0.;hs=vec2(sz*(2.8+3.6*r.y),sz*(.8+.35*r.z));ang+=(r.x-.5)*.5;}`,
  frag: `Mat medium(){float b=bristle(1.7*uS),k=clump();float e=(1.-abs(v)-.16*vn(vec2(D/W*1.3,vR.w*70.+sign(v)*5.)))*W;
   float dry=smoothstep(.55,1.,s)*(.75-.5*uK);float a=smoothstep(0.,1.4*uS,e)*smoothstep(0.,2.5*uS,(1.-s)*vS.x*2.-W*(.9*b*b+.5*v*v))*smoothstep(0.,2.*uS,D-W*(.7*k+.45*v*v))*smoothstep(dry-.12,dry+.1,b*.65+k*.45);
   vec3 c=mix(vC,dragged(.3),.42*(1.-s*.5));c=tint(c,.17)*(.93+.15*(b-.5)+.1*(k-.4));
   float lip=exp(-pow((1.-s)*vS.x*2./W-.75,2.)*9.)*.55,side=smoothstep(.55,.9,abs(v))*.35;
   Mat m=m0(c);m.a=a;m.h=W*(.1+.3*uK)*(.35+.95*b*(.6+.4*k)+lip+side);m.lv=.82;m.gl=.55+.2*b;m.an=.3;return m;}` },

{ id: 'swirl', name: 'Swirling oil', note: 'Long ropes of paint that never break the current of the picture. Saint-Rémy, 1889.',
  unit: 7.5, knob: ['Paint load', .6], detail: .45, relief: 1, lock: .6, wet: 1, area: 30, seg: 20, trace: 1, clip: .26,
  layers: [{ m: 1.6, cov: 2.6 }, { m: 1, cov: 2.2 }, { m: .6, cov: 2 }],
  back: `Mat medium(){Mat m=m0(src(px,14.)*.62);m.h=linen(px)*1.*uS;return m;}`,
  place: `void place(){float d=detail(pos);if(uLay>1.5&&d<.4*uDet+.25*r.w)keep=0.;hs=vec2(sz*(7.+8.*r.y)*mix(1.,.5,d),sz*(.8+.3*r.z));}`,
  frag: `Mat medium(){float b=bristle(1.9*uS),k=clump();float tp=min(1.,min(s,1.-s)*vS.x*2./(W*1.6));float wd=sqrt(clamp(tp,0.,1.));
   float e=(wd-abs(v)-.12*vn(vec2(D/W,vR.w*70.+sign(v)*5.)))*W;float a=smoothstep(0.,1.4*uS,e);float o=v/max(wd,.05);
   float sp=(vR.x-.5)*.34;vec3 c=mix(vC,src(px,W*.8),.3);c=c*(1.+sp)+vec3(.05,.015,-.06)*sp*1.5;c*=.92+.2*(b-.4);
   Mat m=m0(c);m.a=a;m.h=W*(.18+.5*uK)*(sqrt(max(0.,1.-o*o))*.8+.45*b);m.lv=.9;m.gl=.55;m.an=.3;return m;}` },

{ id: 'knife', name: 'Palette knife', note: 'Slabs of paint pulled flat with steel. Clean planes, hard ridges, colour half mixed in the drag.',
  unit: 21, knob: ['Smear', .5], detail: .9, relief: 1, lock: .6, wet: 1, area: 6, seg: 3, trace: .25, clip: .2, min: 1.1,
  layers: [{ m: 2.3, cov: 3 }, { m: 1.25, cov: 2.5 }, { m: .66, cov: 2.2 }, { m: .34, cov: 1.8 }],
  back: `Mat medium(){Mat m=m0(src(px,24.)*.8);m.h=linen(px)*1.2*uS;return m;}`,
  place: `void place(){float d=detail(pos);if(uLay>.5&&d<.12*uLay*uLay*uDet*(.5+r.w))keep=0.;hs=vec2(sz*(1.1+1.5*r.y),sz*(.6+.65*r.z));ang+=(r.x-.5)*.75+(r.w>.72?1.4:0.);}`,
  frag: `Mat medium(){float sk=(vR.x-.5)*.7;float s2=s+v*sk*W/vS.x*.5;float L=vS.x*2.;float n=vn(vec2(v*5.+vR.y*60.,3.));
   float e=min((1.-abs(v))*W,min(s2*L,(1.-s2)*L-W*.35*n))-(vn(vec2(D,v*W)*.14/uS+vR.xy*50.)-.5)*2.2*uS;
   float st=vn(vec2((v+vR.x*40.)*W/(1.3*uS),D/(W*9.)))*.55+vn(vec2((v+vR.z*40.)*W/(5.*uS),D/(W*6.)))*.45;
   float skip=smoothstep(.45,1.,s2)*(.62-.25*vR.w);float a=smoothstep(0.,1.2*uS,e)*smoothstep(skip-.08,skip+.06,st*.75+vn(vec2(D,v*W)*.09/uS+vR.zw*60.)*.4+linen(px)*.14-.08);
   vec2 w=vec2(vn(vec2(v*4.+vR.y*30.,s*1.6)),0.);vec3 pick=src(vP0+vN0*(v+(w.x-.5)*.5)*W*1.25,W*.22);
   float mx=smoothstep(.35,.65,vn(vec2(v*6.+vR.w*80.,s*2.2+vR.x*9.)));vec3 c=mix(vC,pick,uK*(.35+.65*mx)*(1.-.45*s));c=tint(c,.15)*(.96+.09*st);
   float ridge=smoothstep(4.5*uS,1.*uS,abs((1.-v*sign(vR.y-.5))*W-2.5*uS))*.7+smoothstep(6.*uS,1.*uS,abs((1.-s2)*L-W*.35*n-3.*uS))*.9;
   Mat m=m0(c);m.a=a;m.h=uS*(2.6+3.2*vR.z)*(.8+v*sign(vR.y-.5)*.35)+ridge*uS*3.4+st*uS*.65;m.lv=.93;m.gl=.72;m.an=.2;return m;}` },

{ id: 'dry', name: 'Dry brush', note: 'Almost no paint on the brush. It catches the high threads of the canvas and the dark ground shows through.',
  unit: 15, knob: ['Dryness', .5], detail: .8, relief: 1, lock: .5, wet: .35, area: 13, seg: 10, trace: .8, clip: .24,
  layers: [{ m: 2, cov: 3.2 }, { m: 1.15, cov: 3 }, { m: .6, cov: 2.6 }, { m: .32, cov: 2.2 }],
  back: `Mat medium(){vec3 c=src(px,30.);Mat m=m0(mix(vec3(.17,.12,.09),c*.42,.6)*(.85+.3*paper(px*.4)));m.h=linen(px)*2.*uS;return m;}`,
  place: `void place(){float d=detail(pos);if(uLay>.5&&d<.1*uLay*uLay*uDet*(.5+r.w))keep=0.;hs=vec2(sz*(2.6+3.*r.y),sz*(.75+.5*r.z));ang+=(r.x-.5)*.8;}`,
  frag: `Mat medium(){float b=bristle(1.25*uS),k=clump(),t=linen(px);float load=(1.-s*.8)*(1.15-uK*.75)-abs(v)*abs(v)*.35-smoothstep(.12,0.,s)*.4;
   float a=smoothstep(0.,.22,b*.75+k*.45+t*.36-1.12+load*.62);vec3 c=mix(vC,dragged(.4),.25);c=tint(c,.14)*1.04;
   Mat m=m0(c);m.a=a*.93;m.h=a*uS*(.4+.6*b)+t*uS*1.3*(1.-.3*a);m.lv=.5;m.gl=.18;return m;}` },

{ id: 'wet', name: 'Wet into wet', note: 'Alla prima. Every stroke goes into paint that is still moving, so edges melt and colours drag.',
  unit: 16, knob: ['Drag', .6], detail: .8, relief: .8, lock: .5, wet: 1, area: 14, seg: 14, trace: 1, clip: .3, min: 3.2,
  layers: [{ m: 2.2, cov: 3 }, { m: 1.3, cov: 3 }, { m: .7, cov: 2.6 }, { m: .36, cov: 2.2 }],
  back: `Mat medium(){Mat m=m0(src(px,16.));m.h=linen(px)*.5*uS;m.gl=.4;return m;}`,
  place: `void place(){float d=detail(pos);if(uLay>.5&&d<.11*uLay*uLay*uDet*(.5+r.w))keep=0.;hs=vec2(sz*(3.+3.5*r.y),sz*(.8+.4*r.z));ang+=(r.x-.5)*.35;}`,
  frag: `Mat medium(){float b=bristle(2.1*uS),k=clump();float soft=smoothstep(0.,.55,1.-abs(v)-.15*k)*smoothstep(0.,.16,s)*smoothstep(0.,.42,1.-s);
   vec3 c=mix(vC,dragged(.22),uK*(1.-.35*s));c=tint(c,.09)*(.97+.07*(b-.5));
   Mat m=m0(c);m.a=soft*(.5+.42*b);m.h=W*.085*(.3+1.1*b*k*2.)*soft;m.lv=.55;m.gl=.8;m.an=.35;return m;}` },

{ id: 'gouache', name: 'Gouache', note: 'Flat, chalky, opaque. Few decisions, big shapes, visible overlaps and no shine at all.',
  unit: 17, knob: ['Streaks', .4], detail: 1, relief: .8, lock: .4, wet: 0, area: 12, seg: 10, trace: .85, clip: .13, min: 1.1,
  layers: [{ m: 2.6, cov: 3 }, { m: 1.4, cov: 2.6 }, { m: .72, cov: 2.8 }, { m: .36, cov: 3 }, { m: .2, cov: 2 }],
  back: `Mat medium(){Mat m=m0(src(px,24.));m.h=paper(px)*1.2*uS;return m;}`,
  place: `void place(){float d=detail(pos);if(uLay>.5&&d<.1*uLay*uLay*uDet*(.6+.5*r.w)-.15*step(3.5,uLay))keep=0.;hs=vec2(sz*(2.+2.4*r.y),sz*(.85+.4*r.z));ang+=(r.x-.5)*.3;
   float k=lum(col);col*=mix(1.,(floor(k*8.)+.5)/8./max(k,.06),.55);}`,
  frag: `Mat medium(){float b=bristle(1.5*uS),k=clump(),p=paper(px);float e=min((1.-abs(v)-.1*vn(vec2(D/W*1.6,vR.w*70.+sign(v)*5.)))*W,min(D,(1.-s)*vS.x*2.)-W*.22*b);
   float dry=smoothstep(.7,1.,s)*.5*uK;float a=smoothstep(0.,1.3*uS,e)*smoothstep(dry-.1,dry+.08,b*.6+p*.5);
   vec3 c=tint(vC,.045);c*=1.+uK*.22*(b-.5)+.05*(p-.5);c=mix(c,c*.9,smoothstep(3.5*uS,.5*uS,e)*.6);c=mix(c,vec3(dot(c,vec3(.33))),.04)*.96+.025;
   Mat m=m0(c);m.a=a*.96;m.h=uS*(.35+.4*b*uK)+p*uS*.5;m.lv=.6;m.gl=.02;return m;}` },

{ id: 'dabs', name: 'Divided dabs', note: 'Each colour is split into purer neighbours and set side by side. Your eye does the mixing.',
  unit: 7.5, knob: ['Colour split', .3], detail: .5, relief: 1, lock: .9, wet: .8, area: 7, seg: 5, trace: .7, clip: 9.5,
  layers: [{ m: 1.5, cov: 3 }, { m: 1, cov: 3 }, { m: .66, cov: 2.6 }],
  back: `Mat medium(){vec3 c=src(px,14.);Mat m=m0(mix(c,vec3(.86,.8,.68),.35));m.h=linen(px)*1.3*uS;return m;}`,
  place: `void place(){float d=detail(pos);if(uLay>1.5&&d<.4*uDet+.2*r.w)keep=0.;if(uLay<.5&&d>.75)keep=0.;hs=vec2(sz*(1.15+.8*r.y),sz*(.75+.25*r.z));ang+=(r.x-.5)*.6;
   float a=r.w*6.2832;vec3 off=vec3(cos(a),cos(a-2.094),cos(a+2.094));float room=min(1.,4.*lum(col)*(1.05-lum(col))+.12);col=clamp(col+off*uK*.19*room,0.,1.);}`,
  frag: `Mat medium(){float b=bristle(1.8*uS),x=s*2.-1.;float rr=x*x*x*x+v*v+.22*(vn(vec2(atan(v,x)*1.6,vR.x*60.))-.5);float a=smoothstep(1.,1.-2.6*uS/W,rr);
   vec3 c=vC*(.93+.16*(b-.4));Mat m=m0(c);m.a=a;m.h=W*.42*(sqrt(max(0.,1.-rr))*.75+.4*b+smoothstep(.55,.95,s)*.3);m.lv=.75;m.gl=.5;return m;}` },

{ id: 'tempera', name: 'Egg tempera', note: 'It dries in seconds and cannot be blended, so form is built from thousands of fine crossed hatches.',
  unit: 1.55, knob: ['Cross hatch', .45], detail: .4, relief: .6, lock: .7, wet: .3, area: 60, seg: 6, trace: .8, clip: .2,
  layers: [{ m: 2, cov: 3 }, { m: 1.3, cov: 3.5 }, { m: 1, cov: 3.5 }],
  back: `Mat medium(){float p=paper(px*.6);vec3 c=src(px,9.);Mat m=m0(mix(c,vec3(.93,.9,.82),.22)*(.97+.05*p));m.h=p*.5*uS;return m;}`,
  place: `void place(){float d=detail(pos);hs=vec2(sz*(12.+14.*r.y)*mix(1.,.5,d*uDet),max(sz*.62,.7));ang+=(r.x-.5)*.22+(r.w<uK?1.1:0.);
   col=src(pos,2.);float t=r.z-.5;col=clamp(col*(1.+t*.6)+vec3(.05,.02,-.05)*t,0.,1.);}`,
  frag: `Mat medium(){float a=(1.-v*v)*smoothstep(0.,.2,s)*smoothstep(0.,.5,1.-s)*(.6+.5*vn(vec2(D*.12/uS,vR.x*90.)));
   Mat m=m0(vC);m.a=a*.72;m.h=uS*.42*a;m.lv=.2;m.gl=.3;return m;}` },

{ id: 'glass', name: 'Paint on glass', note: 'Slow drying oil pushed around a lit pane with fingertips, the way Petrov animates. Light comes through the thin parts.',
  unit: 15, knob: ['Finger pressure', .55], detail: .9, relief: .8, lock: .75, wet: .8, back_light: .75, area: 11, seg: 12, trace: 1, clip: .28, min: 2.6,
  layers: [{ m: 1.9, cov: 3 }, { m: 1.1, cov: 3 }, { m: .62, cov: 2.6 }, { m: .34, cov: 2.2 }],
  back: `Mat medium(){Mat m=m0(src(px,12.));m.h=uS*2.;m.gl=.5;return m;}`,
  place: `void place(){float d=detail(pos);if(uLay>.5&&d<.11*uLay*uLay*uDet*(.5+r.w))keep=0.;hs=vec2(sz*(3.+4.*r.y),sz*(.85+.3*r.z));ang+=(r.x-.5)*.5;}`,
  frag: `Mat medium(){float L=vS.x*2.;float cap=min(D,L-D)/W;float wd=cap<1.?sqrt(max(0.,1.-(1.-cap)*(1.-cap))):1.;float o=abs(v)/max(wd,.02);
   float a=smoothstep(1.,.76,o+.12*vn(vec2(D/W*2.,vR.x*50.)))*smoothstep(0.,.3,s)*(1.-.5*smoothstep(.6,1.,s));float pr=sin((v*W+.6*W*vn(vec2(D/W*.4,vR.z*60.))+vn(vec2(D/(W*2.),vR.y*30.))*W*.5)/(uS*.95));
   float groove=smoothstep(.95,.3,o);vec3 c=mix(vC,dragged(.18),.75*(1.-.45*s));c=tint(c,.1);
   Mat m=m0(c);m.a=a*.9;float thin=uK*groove*(.75+.35*vn(vec2(v*3.+vR.z*20.,D/W)));
   m.h=uS*(3.3*(1.-thin)+smoothstep(.5,.85,o)*1.1*uK*vn(vec2(D/W*.8,vR.w*80.+sign(v)*3.))*2.+pr*.22*groove*uK+smoothstep(.7,.95,s)*.9);m.lv=.85;m.gl=.6;return m;}` },

{ id: 'wash', name: 'Ink wash', note: 'Coloured ink let loose on damp paper. Pools, dried edges, granulation, then a few dark strokes to hold it together.',
  unit: 9, knob: ['Bleed', .5], detail: .6, relief: .6, lock: .25, wet: 0, area: 16, seg: 14, trace: 1, clip: .3, min: 7.,
  layers: [{ m: 1.1, cov: 1.8 }, { m: .55, cov: 2.6 }],
  back: `vec3 glaze(vec3 acc,float w,float K,float sd,float st){vec2 q=px/uS;float B=uK*uS;
    vec2 o=(vec2(vn(q*.011+sd),vn(q*.011+sd+20.))-.5)*80.*B+(vec2(vn(q*.05+sd),vn(q*.05+sd+9.))-.5)*20.*B;
    vec3 c=src(px+o*w*.09,uS*w);c=mix(c,vec3(1.),smoothstep(.62,.9,lum(c))*.6);float t=lum(c)*K+(vn(q*.011+sd*3.)*.7+vn(q*.04+sd)*.16+vn(q*.11+sd)*.02)*1.3,f=fract(t),g=length(vec2(dFdx(t),dFdy(t)))+1e-4;g=min(g,.12);
    float dist=f/g/uS;float rim=exp(-dist/3.6)*smoothstep(.0003,.0022,g);vec3 dens=-log(clamp(c,.03,.99));
    return acc*exp(-dens*st*(.9+.2*floor(t)/K*0.+rim*1.1-.22*smoothstep(0.,1.,1.-f)));}
   Mat medium(){float p=paper(px),gr=smoothstep(.62,.25,p);vec3 c=vec3(.97,.955,.92);
    c=glaze(c,34.,3.,1.,.34);c=glaze(c,14.,4.,5.,.36);c=glaze(c,5.,5.,11.,.34);
    float d=1.-lum(c);c*=1.-gr*.22*d;c=mix(c,c*.93,smoothstep(.55,.75,fbm(px/uS*.01+40.))*.5);Mat m=m0(c);m.h=p*2.4*uS;m.gl=.02;return m;}`,
  place: `void place(){float d=detail(pos);vec3 a=src(pos,3.),b=src(pos,26.);float k=lum(b)-lum(a);if(k<.075+.05*r.w)keep=0.;
   hs=vec2(sz*(5.+6.*r.y),sz*clamp(k*4.,.2,1.));col=a*a*.9;}`,
  frag: `Mat medium(){float tp=pow(max(0.,sin(3.1416*pow(s,.7))),.6);float b=bristle(1.2*uS),p=paper(px);float a=smoothstep(0.,1.5*uS+W*.25,(tp-abs(v))*W)*smoothstep(.1,.5,b+.9-s*.75-p*.35);
   Mat m=m0(vC);m.a=a*.62;m.h=p*2.4*uS*m.a;m.lv=1.;m.gl=.05;return m;}` },

{ id: 'fling', name: 'Flung enamel', note: 'House paint dripped from a stick on raw canvas. Skeins, puddles and spatter that only resolve from across the room.',
  unit: 5.6, knob: ['Wildness', .4], detail: .5, relief: 1, lock: .6, wet: 1, area: 46, seg: 26, trace: .55, clip: .34, min: 2,
  layers: [{ m: 2.4, cov: 1.5 }, { m: 1.4, cov: 1.5 }, { m: .85, cov: 1.7 }, { m: .5, cov: 1.5 }, { m: .9, cov: .8 }],
  back: `Mat medium(){float t=linen(px);vec3 c=mix(vec3(.8,.74,.62),src(px,30.),.72)*(.86+.2*t);Mat m=m0(c);m.h=t*1.8*uS;return m;}`,
  place: `void place(){float d=detail(pos);if(uLay>3.5){hs=vec2(sz*(.25+2.2*pow(r.y,5.)));clip_=9.5;trace=0.;return;}
   if(uLay>1.5&&d<.3*uDet*(uLay-1.)*r.w*1.6)keep=0.;hs=vec2(sz*(13.+20.*r.y)*mix(1.,.4,d*uDet),sz*(.8+.7*r.z*r.z));ang+=(r.x-.5)*(.5+uK*2.6);trace=mix(.75,.12,uK);col=mix(col,col*(.55+.95*r.w),.7);}`,
  frag: `Mat medium(){float a,h;if(vLay>3.5){vec2 q=vec2(s*2.-1.,v);float R=length(q)*(1.+.12*sin(atan(q.y,q.x)*3.+vR.x*9.));a=smoothstep(1.,1.-1.5*uS/W,R);h=W*.35*sqrt(max(0.,1.-R*R));}
    else{float wd=.22+.8*pow(vn(vec2(D/(W*5.)+vR.x*60.,vR.y*60.)),1.6);wd*=smoothstep(0.,.05,s)*smoothstep(0.,.05,1.-s);float mid=(vn(vec2(D/(W*7.),vR.z*70.))-.5)*1.1*(1.-wd);
     float o=(v-mid)/max(wd,.02);a=smoothstep(0.,1.3*uS,(1.-abs(o))*wd*W);h=min(W*wd*.55,uS*3.2)*pow(max(0.,1.-o*o),.4);}
   Mat m=m0(tint(mix(vC,src(px,W),.2),.1));m.a=a;m.h=h+.4*uS;m.lv=.7;m.gl=.92;return m;}` },

{ id: 'glaze', name: 'Cracked glaze', note: 'Thin oil glazes on panel, four hundred years later. The paint film has shrunk, split and yellowed only in the cracks.',
  unit: 11, knob: ['Age', .5], detail: .9, relief: .8, lock: .8, wet: .8, area: 14, seg: 10, trace: 1, clip: .2, min: 3,
  layers: [{ m: 1.8, cov: 2.6 }, { m: .9, cov: 3 }, { m: .42, cov: 3 }, { m: .22, cov: 2.4 }],
  back: `Mat medium(){Mat m=m0(src(px,8.));m.h=paper(px*.5)*.5*uS;m.gl=.5;return m;}`,
  place: `void place(){float d=detail(pos);if(uLay>.5&&d<.07*uLay*uLay*uDet*(.5+r.w))keep=0.;hs=vec2(sz*(3.+3.*r.y),sz*(.8+.4*r.z));ang+=(r.x-.5)*.3;}`,
  frag: `Mat medium(){float b=bristle(1.6*uS);float a=smoothstep(0.,.8,1.-abs(v))*smoothstep(0.,.25,s)*smoothstep(0.,.45,1.-s);
   Mat m=m0(tint(mix(vC,src(px,W*.35),.35),.05));m.a=a*.7;m.h=uS*.45*b*a;m.lv=.5;m.gl=.72;return m;}`,
  top: `float crack(vec2 q,float w){vec2 g=floor(q);float a=9.,b=9.;vec2 A,B;for(int y=-1;y<=1;y++)for(int x=-1;x<=1;x++){vec2 o=g+vec2(x,y),z=o+.12+.76*hp(o+90.).xy;float d=length(q-z);if(d<a){b=a;B=A;a=d;A=z;}else if(d<b){b=d;B=z;}}
    float e=dot((A+B)*.5-q,normalize(B-A));return e/w;}
   Mat medium(){vec2 q=px/uS;vec2 wv=vec2(fbm(q*.035),fbm(q*.035+30.))*22.+vec2(vn(q*.22),vn(q*.22+8.))*2.6;float zone=smoothstep(.3,.62,fbm(q*.004+3.)+uK*.35-.08);
    float e1=crack((q+wv)/vec2(74.,55.),1./64.),e2=crack((q+wv*1.4)/vec2(24.,19.)+7.,1./21.);
    float w1=.3+.85*uK,a=smoothstep(w1+.6,w1-.4,e1)*smoothstep(0.,.3,uK+.1),b=smoothstep(.8,.05,e2)*zone*step(.12,uK);
    float cup=(exp(-e1/5.)*.9+exp(-e2/2.6)*.45*zone)*uK;float k=max(a*.9,b*.5);
    Mat m=m0(src(px,6.)*.28+vec3(.05,.035,.015));m.a=k;m.h=-uS*.2;m.lv=1.;m.gl=.05;
    if(k<.02){m.c=src(px,3.);m.a=.02;m.h=cup*uS*55.;m.lv=0.;m.gl=.7;}return m;}` },
];
~~~~

</details>

<details>
<summary><code>engine.js</code></summary>

~~~~js
/* Paint engine. WebGL2, no dependencies.
   source image or video -> flow field -> strokes laid back to front -> relief buffers -> one lighting pass.
   Strokes follow the form, stop at edges, drag colour along their bristles and pile up thickness.
   Colour always comes from the source. */
'use strict';

const HEAD = `#version 300 es
precision highp float;precision highp int;precision highp sampler2D;
uniform vec2 uR;uniform float uS,uU,uDet,uFlow,uK,uBoil,uTick;
uniform sampler2D tSrc,tFlow;
#define PI 3.14159265
uvec4 pcg(uvec4 v){v=v*1664525u+1013904223u;v.x+=v.y*v.w;v.y+=v.z*v.x;v.z+=v.x*v.y;v.w+=v.y*v.z;v^=v>>16u;
 v.x+=v.y*v.w;v.y+=v.z*v.x;v.z+=v.x*v.y;v.w+=v.y*v.z;return v;}
vec4 hi(int a,int b){return vec4(pcg(uvec4(uint(a),uint(b),uint(a)^77u,9u)))*(1./4294967295.);}
vec4 hp(vec2 p){ivec2 i=ivec2(floor(p));return hi(i.x+i.y*7919,i.y);}
float vn(vec2 p){vec2 i=floor(p),f=p-i;f=f*f*(3.-2.*f);
 return mix(mix(hp(i).x,hp(i+vec2(1,0)).x,f.x),mix(hp(i+vec2(0,1)).x,hp(i+vec2(1,1)).x,f.x),f.y);}
float fbm(vec2 p){return vn(p)*.5+vn(p*2.03+7.)*.27+vn(p*4.1+3.)*.15+vn(p*8.3+1.)*.08;}
mat2 rot(float a){float c=cos(a),s=sin(a);return mat2(c,s,-s,c);}
vec3 src(vec2 p,float w){return textureLod(tSrc,p/uR,log2(max(w*float(textureSize(tSrc,0).x)/uR.x,1.))).rgb;}
vec2 ax(vec2 p){vec2 f=texture(tFlow,p/uR).xy;f=mix(vec2(cos(1.),sin(1.)),f,uFlow);return f/(length(f)+1e-5);}
float fang(vec2 p){vec2 f=ax(p);return .5*atan(f.y,f.x);}
float detail(vec2 p){return texture(tFlow,p/uR).w;}
float lum(vec3 c){return dot(c,vec3(.299,.587,.114));}
float sizeAt(float d){return mix(1.,mix(1.45,.5,d),uDet);}
`;
const FS = `#version 300 es
void main(){vec2 p=vec2((gl_VertexID<<1)&2,gl_VertexID&2);gl_Position=vec4(p*2.-1.,0,1);}`;

const GOUT = `
layout(location=0) out vec4 o0;layout(location=1) out vec4 o1;layout(location=2) out vec4 o2;
// a: how much this paint hides the colour below. lv: how much it levels the relief below. h: thickness it adds, px
struct Mat{vec3 c;float a,h,lv;vec2 t;float an,gl,ss;};
Mat m0(vec3 c){return Mat(c,1.,0.,1.,vec2(1,0),0.,.1,0.);}
void put(Mat m){m.a=clamp(m.a,0.,1.);float l=clamp(m.lv,0.,1.)*m.a;o0=vec4(m.c*m.a,m.a);o1=vec4(m.h*m.a,m.t*l,l);o2=vec4(m.gl*m.a,m.ss*m.a,m.an*m.a,m.a);}
`;

// what the paint sits on
const SURF = `
float linen(vec2 p){vec2 q=p/(uS*4.6);q+=(vec2(vn(q*vec2(.21,.9)),vn(q*vec2(.9,.21)+7.))-.5)*.55;vec2 i=floor(q),f=(fract(q)-.5)*2.;
 float w=.5+.5*sin(PI*(q.y+i.x)),x=.5+.5*sin(PI*(q.x+i.y+1.));vec2 k=.78+.44*vec2(vn(vec2(i.x*3.1,q.y*.3)),vn(vec2(i.y*3.7+40.,q.x*.3)));
 return max((1.-f.x*f.x)*w*k.x,(1.-f.y*f.y)*x*k.y);}
float paper(vec2 p){p/=uS;return vn(p*.16)*.4+vn(p*.37+5.)*.35+vn(p*.8+2.)*.25;}
`;
const P = {
tensor: HEAD + `out vec4 o;void main(){vec2 p=gl_FragCoord.xy*uU;float w=uU;
 vec3 a=src(p+vec2(-w,-w),w),b=src(p+vec2(0,-w),w),c=src(p+vec2(w,-w),w),d=src(p+vec2(-w,0),w),
 e=src(p+vec2(w,0),w),f=src(p+vec2(-w,w),w),g=src(p+vec2(0,w),w),h=src(p+vec2(w,w),w);
 vec3 x=(c+2.*e+h-a-2.*d-f)*.25,y=(f+2.*g+h-a-2.*b-c)*.25;
 float E=dot(x,x),G=dot(y,y),F=dot(x,y),m=sqrt(E+G);o=vec4(-(E-G),-2.*F,E+G,E+G)/(m+1e-4);}`,
blur: HEAD + `uniform sampler2D tA;uniform vec2 uD;out vec4 o;void main(){ivec2 s=textureSize(tA,0);vec4 a=vec4(0);float n=0.;
 for(int i=-8;i<=8;i++){float w=exp(-float(i*i)/28.);a+=w*texture(tA,(gl_FragCoord.xy+uD*float(i))/vec2(s));n+=w;}o=a/n;}`,
flow: HEAD + `uniform sampler2D tA,tB;out vec4 o;void main(){vec2 uv=gl_FragCoord.xy/vec2(textureSize(tA,0));
 vec4 f=texture(tA,uv),c=texture(tB,uv);vec2 q=uv*uR/max(uR.x,uR.y);
 float n=(vn(q*2.5+3.)+.5*vn(q*5.))*5.;
 vec2 v=f.xy+c.xy*.7+vec2(cos(n),sin(n))*.018;
 o=vec4(v/(length(v)+1e-5),length(f.xy)/(f.z+1e-4),smoothstep(.02,.26,f.z*.7+c.z*.3));}`,
linear: HEAD + `out vec4 o;void main(){o=vec4(pow(src(gl_FragCoord.xy,1.),vec3(2.2)),1);}`,

field: m => HEAD + GOUT + SURF + `vec2 px;${m}
void main(){px=gl_FragCoord.xy;put(medium());}`,
markV: m => HEAD + `uniform vec2 uGrid;uniform float uLay,uNL,uM,uTrace,uClip,uMin;uniform int uSeg;uniform uint uP;
flat out vec4 vR;flat out vec3 vC;flat out vec2 vS,vP0,vN0;flat out float vLay;out vec2 vL,vT;
vec4 r;vec2 pos,hs;float ang,keep,sz,trace,clip_;vec3 col;
// the next heading. A hand cannot turn 90 degrees mid stroke, so sharp seams in the flow are ridden straight over
vec2 turn(vec2 p,vec2 d,mat2 o){vec2 g=o*(rot(fang(p))*vec2(1,0));float k=dot(g,d);if(k<0.){g=-g;k=-k;}return normalize(mix(d,g,trace*smoothstep(.72,.97,k)));}
${m}
void main(){uint n=uint(uGrid.x*uGrid.y);int id=int((uint(gl_InstanceID)*uP)%n);
 r=hi(id,int(uLay)*13+3);vec4 j=hi(id,int(uTick)+91),q=hi(id,int(uLay)+57);
 pos=(vec2(id%int(uGrid.x),id/int(uGrid.x))+q.xy)/uGrid*uR*1.06-uR*.03;pos+=(j.xy-.5)*uBoil*uU*1.6;
 sz=uU*uM;float a0=fang(pos);ang=a0+(j.z-.5)*uBoil*.7;keep=1.;hs=vec2(sz*4.,sz);trace=uTrace;clip_=uClip;col=src(pos,sz*1.2);
 place();if(keep<.5){gl_Position=vec4(9,9,9,1);return;}
 mat2 o=rot(ang-a0);vec2 d0=rot(ang)*vec2(1,0);float lim[2];lim[0]=lim[1]=hs.x;
 if(clip_<9.)for(int k=0;k<2;k++){vec2 p=pos,d=k==0?-d0:d0;float st=hs.x/8.;for(int i=1;i<=8;i++){if(trace>0.)d=turn(p,d,o);p+=d*st;
   if(i>1&&distance(src(p,hs.y),col)>clip_){lim[k]=st*(float(i)-.6);break;}}}
 if(lim[0]+lim[1]<hs.y*uMin){gl_Position=vec4(9,9,9,1);return;}
 int row=gl_VertexID>>1;float u=float(row)/float(uSeg),v=float(gl_VertexID&1)*2.-1.;
 float t=mix(-lim[0],lim[1],u);vec2 p=pos,d=t<0.?-d0:d0;vec2 s0=pos,ds=-d0;
 if(trace>0.){float st=hs.x/8.;for(int i=0;i<8;i++){float k=min(st,abs(t)-float(i)*st);if(k>0.){d=turn(p,d,o);p+=d*k;}
   k=min(st,lim[0]-float(i)*st);if(k>0.){ds=turn(s0,ds,o);s0+=ds*k;}}}
 else{p+=d*abs(t);s0+=ds*lim[0];}
 if(t<0.)d=-d;ds=-ds;vT=d;vL=vec2(u,v);vS=vec2((lim[0]+lim[1])*.5,hs.y);vR=r;vC=col;vP0=s0;vN0=vec2(-ds.y,ds.x);vLay=uLay;
 gl_Position=vec4((p+vec2(-d.y,d.x)*v*hs.y)/uR*2.-1.,0,1);}`,
markF: m => HEAD + GOUT + SURF + `flat in vec4 vR;flat in vec3 vC;flat in vec2 vS,vP0,vN0;flat in float vLay;in vec2 vL,vT;vec2 px;
// s: 0..1 along the stroke, v: -1..1 across it, W: half width px, D: distance travelled px
float s,v,W,D;
float bristle(float per){float n=W/per;return vn(vec2((v+vR.x*37.)*n,D/(W*5.)+vR.y*9.))*.6+vn(vec2((v+vR.y*53.)*n*2.3,D/(W*2.6)))*.4;}
float clump(){return vn(vec2((v+vR.z*31.)*2.6,D/(W*4.)+vR.x*40.));}
vec3 dragged(float w){return src(vP0+vN0*v*W,W*w);} // what the bristle picked up where it landed
vec3 tint(vec3 c,float a){return c*(1.+(vR.y-.5)*a)+(vR.zxw-.5)*a*.16;}
${m}
void main(){px=gl_FragCoord.xy;s=vL.x;v=vL.y;W=vS.y;D=s*vS.x*2.;Mat m=medium();m.t=normalize(vT)*1.;if(m.a<.004)discard;put(m);}`,

/* two media in one picture, joined where the source says so */
mix: HEAD + `uniform sampler2D a0,a1,a2,b0,b1,b2;uniform int uMask;uniform float uCut;
layout(location=0) out vec4 o0;layout(location=1) out vec4 o1;layout(location=2) out vec4 o2;
void main(){vec2 p=gl_FragCoord.xy;ivec2 q=ivec2(p);vec3 c=src(p,10.);float m=lum(c);
 if(uMask==1)m=(c.r-c.b)*1.2+.5;if(uMask==2)m=detail(p);if(uMask==3)m=(max(c.r,max(c.g,c.b))-min(c.r,min(c.g,c.b)))*1.3;
 if(uMask==4)m=p.x/uR.x;
 bool A=m+(vn(p*.03)-.5)*.14>uCut;
 if(A){o0=texelFetch(a0,q,0);o1=texelFetch(a1,q,0);o2=texelFetch(a2,q,0);}
 else{o0=texelFetch(b0,q,0);o1=texelFetch(b1,q,0);o2=texelFetch(b2,q,0);}}`,

light: HEAD + `uniform sampler2D g0,g1,g2;uniform vec3 uL;uniform float uRel,uWet,uBack;out vec4 o;
float H(vec2 p){return texture(g1,p/uR).x*uRel;}
float room(vec3 d){float a=smoothstep(.4,.15,abs(d.x+.45))*smoothstep(.5,.2,abs(d.y-.45));return a+smoothstep(-.4,1.,d.y)*.1;}
void main(){vec2 p=gl_FragCoord.xy;ivec2 q=ivec2(p);vec4 A=texelFetch(g0,q,0),B=texelFetch(g1,q,0),C=texelFetch(g2,q,0);
 float h=B.x*uRel;vec2 d=vec2(H(p+vec2(1,0))-H(p-vec2(1,0)),H(p+vec2(0,1))-H(p-vec2(0,1)))*.5;d/=1.+length(d)*.35;
 vec3 N=normalize(vec3(-d,1)),V=vec3(0,0,1),Lv=uL-vec3(p,0),L=normalize(Lv);
 float jit=fract(52.9829*fract(dot(p,vec2(.06711,.00584)))),sh=0.;vec2 dir=normalize(L.xy+1e-5);float tn=L.z/max(length(L.xy),.02);
 for(int i=0;i<12;i++){float t=(float(i)+.4+jit*.9)*(1.+float(i)*.14)*uS;sh=max(sh,(H(p+dir*t)-h-t*tn)/(1.4*uS+t*.22));}sh=1.-clamp(sh,0.,1.)*.72;
 float ao=0.;for(int i=0;i<10;i++){float a=(float(i)+jit)*2.4,t=(1.5+float(i)*1.5)*uS;ao+=clamp((H(p+vec2(cos(a),sin(a))*t)-h)/t,0.,1.4);}ao=1./(1.+ao*.13);
 vec3 al=pow(clamp(A.rgb,0.,1.),vec3(2.2));float gl=C.x*uWet,ss=C.y;
 vec3 key=vec3(1.05,1.,.94),amb=vec3(.94,.98,1.06);
 float nl=max((dot(N,L)+ss*.4)/(1.+ss*.4),0.)/max(L.z,.3);vec3 c=al*(key*nl*mix(sh,1.,ss*.4)*.68+amb*ao*.36);
 vec3 Hv=normalize(L+V);float nh=max(dot(N,Hv),0.),pw=mix(8.,260.,gl*gl);float sp=pow(nh,pw)*(pw+8.)*.0085*gl;
 vec2 tt=B.yz/(length(B.yz)+1e-4);vec3 T=normalize(vec3(tt,dot(tt,d)));float th=dot(T,Hv);sp=mix(sp,pow(max(1.-th*th,0.),40.)*.16*gl*nh,C.z);
 c+=sp*sh*key+room(reflect(-V,N))*gl*gl*.13*(.3+.7*sh);
 if(uBack>0.){float thick=max(h,0.)/(uS*3.2);vec3 tr=pow(al,vec3(.55+.55*thick))*exp(-thick*.55)*1.5;c=mix(c,tr+sp*sh*.5,uBack);} // light from behind, through the paint
 o=vec4(max(c,0.),1);}`,
show: HEAD + `uniform sampler2D tLit,tLin;uniform float uLock,uSplit;uniform vec2 uOut;out vec4 o;
vec3 lo(sampler2D t,vec2 u){float L=log2(max(uR.x,uR.y)/42.);vec2 k=exp2(L)/uR*.5;vec3 c=vec3(0);
 for(int j=-1;j<=1;j++)for(int i=-1;i<=1;i++)c+=textureLod(t,u+vec2(i,j)*k,L).rgb*(i==0?2.:1.)*(j==0?2.:1.);return c/16.;}
void main(){vec2 u=gl_FragCoord.xy/uOut;vec3 c=texture(tLit,u).rgb;
 vec3 a=lo(tLit,u)+.004,b=lo(tLin,u)+.004;c*=mix(vec3(1),clamp(b/a,.45,2.6),uLock);
 c=mix(c,1.-exp(-c*1.35),smoothstep(.72,1.5,max(c.r,max(c.g,c.b))));
 c=pow(max(c,0.),vec3(1./2.2));if(u.x<uSplit)c=textureLod(tSrc,u,0.).rgb;
 if(uSplit>0.&&abs(u.x-uSplit)*uOut.x<1.)c=vec3(1);
 o=vec4(c+(hp(gl_FragCoord.xy).x-.5)/255.,1);}`,
};

class Painter {
  constructor(canvas, media) {
    const gl = this.gl = canvas.getContext('webgl2', { antialias: false, alpha: false, preserveDrawingBuffer: true, powerPreference: 'high-performance' });
    if (!gl) throw Error('This browser has no WebGL2.');
    if (!gl.getExtension('EXT_color_buffer_float')) throw Error('This GPU cannot render to float textures.');
    this.canvas = canvas; this.media = media; this.progs = {}; this.tick = 0;
    gl.bindVertexArray(gl.createVertexArray()); gl.pixelStorei(gl.UNPACK_FLIP_Y_WEBGL, true);
    this.src = gl.createTexture(); this.layers = [{}, {}];
  }
  // ---- plumbing
  prog(key, vs, fs) {
    if (this.progs[key]) return this.progs[key];
    const gl = this.gl, p = gl.createProgram();
    for (const [t, s] of [[gl.VERTEX_SHADER, vs], [gl.FRAGMENT_SHADER, fs]]) {
      const o = gl.createShader(t); gl.shaderSource(o, s); gl.compileShader(o);
      if (!gl.getShaderParameter(o, gl.COMPILE_STATUS)) throw Error(key + ': ' + gl.getShaderInfoLog(o));
      gl.attachShader(p, o);
    }
    gl.linkProgram(p);
    if (!gl.getProgramParameter(p, gl.LINK_STATUS)) throw Error(key + ' link: ' + gl.getProgramInfoLog(p));
    const u = {}; for (let i = 0, n = gl.getProgramParameter(p, gl.ACTIVE_UNIFORMS); i < n; i++) {
      const a = gl.getActiveUniform(p, i); u[a.name] = { l: gl.getUniformLocation(p, a.name), t: a.type };
    }
    return this.progs[key] = { p, u };
  }
  use(pr, vals) {
    const gl = this.gl; gl.useProgram(pr.p); let unit = 0;
    const all = { uR: [this.W, this.H], uS: Math.max(this.W, this.H) / 1400, tSrc: this.src, tFlow: this.flow && this.flow.tex[0], uTick: this.tick, ...vals };
    for (const k in pr.u) {
      const v = all[k], { l, t } = pr.u[k]; if (v === undefined) continue;
      if (t === gl.SAMPLER_2D) { gl.activeTexture(gl.TEXTURE0 + unit); gl.bindTexture(gl.TEXTURE_2D, v); gl.uniform1i(l, unit++); }
      else if (t === gl.FLOAT) gl.uniform1f(l, v); else if (t === gl.INT) gl.uniform1i(l, v); else if (t === gl.UNSIGNED_INT) gl.uniform1ui(l, v);
      else if (t === gl.FLOAT_VEC2) gl.uniform2f(l, v[0], v[1]); else gl.uniform3f(l, v[0], v[1], v[2]);
    }
  }
  target(w, h, fmts, depth) {
    const gl = this.gl, fb = gl.createFramebuffer(), tex = []; gl.bindFramebuffer(gl.FRAMEBUFFER, fb);
    fmts.forEach((f, i) => {
      const t = gl.createTexture(), near = f === 'RGBA32F' || f === 'RG32F'; gl.bindTexture(gl.TEXTURE_2D, t);
      gl.texStorage2D(gl.TEXTURE_2D, f === 'MIP' ? Math.floor(Math.log2(Math.max(w, h))) + 1 : 1, gl[f === 'MIP' ? 'RGBA16F' : f], w, h);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, near ? gl.NEAREST : f === 'MIP' ? gl.LINEAR_MIPMAP_LINEAR : gl.LINEAR);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, near ? gl.NEAREST : gl.LINEAR);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE); gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
      gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0 + i, gl.TEXTURE_2D, t, 0); tex.push(t);
    });
    gl.drawBuffers(fmts.map((_, i) => gl.COLOR_ATTACHMENT0 + i));
    let rb; if (depth) { rb = gl.createRenderbuffer(); gl.bindRenderbuffer(gl.RENDERBUFFER, rb); gl.renderbufferStorage(gl.RENDERBUFFER, gl.DEPTH_COMPONENT24, w, h); gl.framebufferRenderbuffer(gl.FRAMEBUFFER, gl.DEPTH_ATTACHMENT, gl.RENDERBUFFER, rb); }
    return { fb, tex, w, h, rb };
  }
  free(t) { if (!t) return; const gl = this.gl; gl.deleteFramebuffer(t.fb); t.tex.forEach(x => gl.deleteTexture(x)); if (t.rb) gl.deleteRenderbuffer(t.rb); }
  to(t) { const gl = this.gl; gl.bindFramebuffer(gl.FRAMEBUFFER, t ? t.fb : null); gl.viewport(0, 0, t ? t.w : this.canvas.width, t ? t.h : this.canvas.height); }
  full(key, t, vals, fs) { this.to(t); this.use(this.prog(key, FS, fs || P[key]), vals); this.gl.drawArrays(this.gl.TRIANGLES, 0, 3); }

  // ---- source
  resize(sw, sh, long) {
    const k = long / Math.max(sw, sh), W = Math.round(sw * k), H = Math.round(sh * k);
    if (W === this.W && H === this.H) return; this.W = W; this.H = H; this.canvas.width = W; this.canvas.height = H;
    const G = ['RGBA16F', 'RGBA16F', 'RGBA8'], ak = 480 / Math.max(W, H), aw = Math.round(W * ak), ah = Math.round(H * ak);
    ['T0', 'T1', 'T2', 'flow', 'lit', 'lin', 'mixG'].forEach(n => this.free(this[n])); this.mixG = null;
    this.T0 = this.target(aw, ah, ['RGBA16F']); this.T1 = this.target(aw, ah, ['RGBA16F']); this.T2 = this.target(aw, ah, ['RGBA16F']);
    this.flow = this.target(aw, ah, ['RGBA16F']); this.lit = this.target(W, H, ['MIP']); this.lin = this.target(W, H, ['MIP']); this.ak = 1 / ak;
    this.layers = this.layers.map(L => { this.free(L.G); return {}; }); this.Gf = G;
  }
  upload(el) { // image, canvas or video
    const gl = this.gl; gl.activeTexture(gl.TEXTURE0); gl.bindTexture(gl.TEXTURE_2D, this.src);
    gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA8, gl.RGBA, gl.UNSIGNED_BYTE, el); gl.generateMipmap(gl.TEXTURE_2D);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.LINEAR_MIPMAP_LINEAR);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE); gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
    this.full('tensor', this.T0, { uU: this.ak });
    const bl = (a, b, d) => this.full('blur', b, { tA: a.tex[0], uD: d });
    bl(this.T0, this.T1, [.7, 0]); bl(this.T1, this.T0, [0, .7]);
    bl(this.T0, this.T1, [4, 0]); bl(this.T1, this.T2, [0, 4]);
    this.full('flow', this.flow, { tA: this.T0.tex[0], tB: this.T2.tex[0] });
    this.full('linear', this.lin, {}); gl.bindTexture(gl.TEXTURE_2D, this.lin.tex[0]); gl.generateMipmap(gl.TEXTURE_2D);
  }

  // ---- laying marks
  common(m, o) { const u = m.unit * o.size * Math.max(this.W, this.H) / 1400; return { uU: u, uDet: o.detail, uFlow: o.flow, uK: o.knob, uBoil: o.boil }; }
  lay(i, m, o) {
    const L = this.layers[i], gl = this.gl, c = this.common(m, o); L.G = L.G || this.target(this.W, this.H, this.Gf);
    this.full('f_' + m.id, L.G, c, P.field(m.back)); if (!m.layers) return L.G;
    const pr = this.prog('m_' + m.id, P.markV(m.place), P.markF(m.frag)), seg = m.seg || 1;
    this.to(L.G); gl.enable(gl.BLEND); gl.blendFunc(gl.ONE, gl.ONE_MINUS_SRC_ALPHA);
    m.layers.forEach((y, k) => { // big strokes first, small ones last, shuffled within a layer
      const n = Math.min(62000, this.W * this.H / ((c.uU * y.m) ** 2 * m.area) * y.cov), gx = Math.max(1, Math.round(Math.sqrt(n * this.W / this.H))), gy = Math.max(1, Math.round(n / gx)), N = gx * gy;
      const gcd = (a, b) => b ? gcd(b, a % b) : a; let p = Math.max(1, Math.round(N * .618)); while (gcd(p, N) > 1) p++;
      this.use(pr, { ...c, uGrid: [gx, gy], uP: p, uLay: k, uNL: m.layers.length, uM: y.m, uSeg: seg, uTrace: m.trace ?? 1, uClip: m.clip ?? .22, uMin: m.min ?? 1.5 });
      gl.drawArraysInstanced(gl.TRIANGLE_STRIP, 0, 2 * (seg + 1), N);
    });
    if (m.top) this.full('t_' + m.id, L.G, c, P.field(m.top));
    gl.disable(gl.BLEND); return L.G;
  }
  // ---- one picture. o: {a:{id,size,...}, b:null|{...}, mask, cut, relief, lock, light:[x,y,z], split}
  build(o) {
    const get = k => this.media.find(m => m.id === k), a = this.lay(0, get(o.a.id), o.a);
    this.G = a; if (!o.b) return; const b = this.lay(1, get(o.b.id), o.b);
    this.mixG = this.mixG || this.target(this.W, this.H, this.Gf);
    this.full('mix', this.mixG, { a0: a.tex[0], a1: a.tex[1], a2: a.tex[2], b0: b.tex[0], b1: b.tex[1], b2: b.tex[2], uMask: o.mask, uCut: o.cut }); this.G = this.mixG;
  }
  light(o) {
    const gl = this.gl, m = Math.max(this.W, this.H), l = o.light, g = this.G.tex;
    this.full('light', this.lit, { g0: g[0], g1: g[1], g2: g[2], uL: [l[0] * this.W, l[1] * this.H, l[2] * m], uRel: o.relief, uWet: o.wet ?? 1, uBack: o.back || 0 });
    gl.activeTexture(gl.TEXTURE0); gl.bindTexture(gl.TEXTURE_2D, this.lit.tex[0]); gl.generateMipmap(gl.TEXTURE_2D);
    this.full('show', null, { tLit: this.lit.tex[0], tLin: this.lin.tex[0], uLock: o.lock, uSplit: o.split || 0, uOut: [this.canvas.width, this.canvas.height] });
  }
}
window.Painter = Painter;
~~~~

</details>

<details>
<summary><code>app.js</code></summary>

~~~~js
'use strict';
{
const $ = i => document.getElementById(i), say = t => { $('msg').textContent = t; };
const base = m => ({ size: 1, detail: m.detail, flow: 1, knob: m.knob[1], relief: m.relief, wet: m.wet, lock: m.lock });
const S = { paint: 'impasto', two: '', mask: 0, cut: .45, boil: .25, hold: 12, res: 1400, split: 0, light: [-.2, 1.25, .5], src: 'coffee.jpg', set: {} };
const med = id => MEDIA.find(m => m.id === id), cur = () => S.set[S.paint] = S.set[S.paint] || base(med(S.paint));
let P, el, isVideo = false, dirty = 3, last = 0, recording = null, downloads = null; // dirty: 1 light, 2 strokes, 3 source

const sliders = {
  stroke: [['size', 'Stroke size', .4, 3], ['detail', 'Fine strokes', 0, 1], ['flow', 'Follow the form', 0, 1], ['knob', '', 0, 1]],
  surface: [['relief', 'Thickness', 0, 2.5], ['wet', 'Wet shine', 0, 1.6], ['lock', 'Hold true colour', 0, 1]],
  cutBox: [['cut', 'How much', 0, 1]], motion: [['boil', 'Hand wobble', 0, 1], ['split', 'Show original', 0, 1]],
};
const own = k => k in base(MEDIA[0]) ? cur() : S;
for (const box in sliders) $(box).innerHTML = sliders[box].map(([k, n, a, b]) => `<label class="s" for="r_${k}"><span id="n_${k}">${n}</span><input type="range" id="r_${k}" min="${a}" max="${b}" step="0.01"><output id="o_${k}"></output></label>`).join('');
const all = Object.values(sliders).flat();
for (const [k] of all) $('r_' + k).addEventListener('input', e => { own(k)[k] = +e.target.value; $('o_' + k).textContent = Math.round(e.target.value * 100); mark(['relief', 'wet', 'lock', 'split'].includes(k) ? 1 : 2); });
$('paints').innerHTML = MEDIA.map((m, i) => `<button id="p_${m.id}" data-id="${m.id}"><i style="background-position:${i % 4 / 3 * 100}% ${(i / 4 | 0) / 2 * 100}%"></i>${m.name}</button>`).join('');
$('two').innerHTML = '<option value="">Nothing</option>' + MEDIA.map(m => `<option value="${m.id}">${m.name}</option>`).join('');

function sync() {
  const m = med(S.paint); $('note').textContent = m.note; $('n_knob').textContent = m.knob[0];
  for (const [k] of all) { const v = own(k)[k]; $('r_' + k).value = v; $('o_' + k).textContent = Math.round(v * 100); }
  document.querySelectorAll('#paints button').forEach(b => b.setAttribute('aria-pressed', b.dataset.id === S.paint));
  ['cat', 'cup', 'flower'].forEach(b => $(b).setAttribute('aria-pressed', $(b).dataset.src === S.src));
  $('two').value = S.two; $('mask').value = S.mask; $('hold').value = S.hold; $('res').value = S.res; $('mixer').hidden = !S.two;
}
const mark = d => { dirty = Math.max(dirty, d); claude_save(); };
const claude_save = () => window.claude?.hot?.snapshot?.(() => S);

function opts() {
  const a = cur(), one = id => ({ id, ...(S.set[id] || base(med(id))), boil: S.boil });
  return { a: one(S.paint), b: S.two ? one(S.two) : null, mask: +S.mask, cut: S.cut, relief: a.relief, wet: a.wet, lock: a.lock, light: S.light, split: S.split, back: S.two ? 0 : med(S.paint).back_light || 0 };
}
function size() { const w = el.videoWidth || el.naturalWidth, h = el.videoHeight || el.naturalHeight; P.resize(w, h, Math.min(+S.res, P.gl.getParameter(P.gl.MAX_TEXTURE_SIZE))); }
function frame(now) {
  requestAnimationFrame(frame); if (!P || !el) return;
  const beat = now - last >= 1000 / S.hold - 4, moving = isVideo && !el.paused && !reduce.matches || recording;
  if (moving && beat) { dirty = 3; if (S.boil > 0) P.tick++; }
  if (!dirty) return; if (moving && !beat && dirty < 2) { P.light(opts()); dirty = 0; return; }
  if (dirty === 3 && moving) last = now;
  const t = performance.now(), o = opts();
  try { if (dirty === 3) { size(); P.upload(el); } if (dirty >= 2) P.build(o); P.light(o); say(''); }
  catch (e) { say('This paint failed on your GPU. ' + e.message.slice(0, 160)); }
  dirty = 0; $('stat').textContent = `${P.W} × ${P.H}`;
}
const reduce = matchMedia('(prefers-reduced-motion: reduce)');

async function load(blob, name) {
  const url = URL.createObjectURL(blob), video = blob.type.startsWith('video') || /\.(mp4|webm|mov)$/i.test(name);
  const old = el; const n = document.createElement(video ? 'video' : 'img');
  await new Promise((ok, no) => {
    n.onerror = () => no(Error('That file could not be opened. Try JPEG, PNG, WebP, MP4 or WebM.'));
    if (video) { n.muted = n.loop = n.playsInline = true; n.preload = 'auto'; n.onloadeddata = ok; } else n.onload = ok; n.src = url;
  });
  if (old?.pause) old.pause(); if (old) URL.revokeObjectURL(old.src);
  el = n; isVideo = video; if (video) { if (S.res > 1400) { S.res = 1000; } await n.play().catch(() => {}); }
  sync(); dirty = 3;
}
const sample = async f => { const r = await fetch(f); if (!r.ok) throw Error('The sample did not load. Open a file of your own.'); S.src = f; await load(new Blob([await r.arrayBuffer()], { type: f.endsWith('mp4') ? 'video/mp4' : 'image/jpeg' }), f); };
const tryIt = f => f().catch(e => say(e.message));
const take = f => f && tryIt(() => { S.src = f.name; return load(f, f.name); });

$('file').addEventListener('change', e => { take(e.target.files[0]); e.target.value = ''; });
['cat', 'cup', 'flower'].forEach(b => $(b).addEventListener('click', () => tryIt(() => sample($(b).dataset.src))));
addEventListener('dragover', e => { e.preventDefault(); document.body.classList.add('drop'); });
addEventListener('dragleave', e => { if (!e.relatedTarget) document.body.classList.remove('drop'); });
addEventListener('drop', e => { e.preventDefault(); document.body.classList.remove('drop'); take(e.dataTransfer.files[0]); });
addEventListener('paste', e => take([...e.clipboardData.files][0]));
$('paints').addEventListener('click', e => { const b = e.target.closest('button'); if (b) { S.paint = b.dataset.id; sync(); mark(2); } });
$('two').addEventListener('change', e => { S.two = e.target.value; sync(); mark(2); });
$('mask').addEventListener('change', e => { S.mask = +e.target.value; mark(2); });
$('hold').addEventListener('change', e => { S.hold = +e.target.value; mark(1); });
$('res').addEventListener('change', e => { S.res = +e.target.value; mark(3); });
$('reset').addEventListener('click', () => { delete S.set[S.paint]; cur(); sync(); mark(2); });
const aim = e => { const r = $('c').getBoundingClientRect(); S.light = [(e.clientX - r.left) / r.width, 1 - (e.clientY - r.top) / r.height, .22]; mark(1); };
$('c').addEventListener('pointerdown', e => { $('c').setPointerCapture(e.pointerId); aim(e); });
$('c').addEventListener('pointermove', e => { if (e.buttons) aim(e); });

$('png').addEventListener('click', () => { P.light(opts()); $('c').toBlob(async b => { try { await downloads.save({ filename: `wet-paint-${S.paint}.png`, data: b }); } catch { say('The picture was not saved.'); } }); });
$('rec').addEventListener('click', () => {
  if (recording) return recording.stop();
  const type = ['video/mp4;codecs=avc1.640028', 'video/webm;codecs=vp9', 'video/webm'].find(t => MediaRecorder.isTypeSupported(t));
  const parts = [], r = new MediaRecorder($('c').captureStream(S.hold), { mimeType: type, videoBitsPerSecond: 24e6 });
  const long = isVideo ? Math.min(el.duration, 60) : 4; if (isVideo) { el.currentTime = 0; el.play().catch(() => {}); }
  r.ondataavailable = e => parts.push(e.data);
  r.onstop = async () => { recording = null; $('rec').textContent = 'Record video'; try { await downloads.save({ filename: `wet-paint-${S.paint}.${type.includes('mp4') ? 'mp4' : 'webm'}`, data: new Blob(parts, { type: type.split(';')[0] }) }); } catch { say('The video was not saved.'); } };
  recording = r; r.start(); $('rec').textContent = 'Stop and save'; setTimeout(() => r.state === 'recording' && r.stop(), long * 1000);
});
window.claude?.use?.('downloads').then(d => { downloads = d; if (d) { $('png').hidden = false; $('rec').hidden = !window.MediaRecorder; } }).catch(() => {});

function start(d) {
  if (d && d.set) { for (const k in S) if (k in d) S[k] = d[k]; if (!med(S.paint)) S.paint = 'impasto'; }
  if (!['cat.jpg', 'coffee.jpg', 'flower.mp4'].includes(S.src)) S.src = 'coffee.jpg'; // an opened file does not survive a reload
  sync();
  try { P = new Painter($('c'), MEDIA); } catch (e) { say(e.message + ' Try a current Chrome, Edge, Safari or Firefox on a computer with a GPU.'); return; }
  $('c').addEventListener('webglcontextlost', () => say('The GPU dropped the canvas. Reload the page, then try a smaller detail setting.'));
  tryIt(() => sample(S.src)); requestAnimationFrame(frame);
}
if (window.claude?.hot?.ready) window.claude.hot.ready(start); else start(window.claude?.hot?.data);
}
~~~~

</details>

<details>
<summary><code>index.html</code></summary>

~~~~html
<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8">
<title>Wet paint</title>
<meta name="claude:search" content="A paint simulator that turns any image or video into physical looking paint while keeping the source colours. Pick from twelve paints such as impasto, palette knife, wet into wet, gouache, ink wash and paint on glass, tune the strokes, and drag a light across the relief. A photo to painting filter and style lab, similar in spirit to FotoSketcher, running on the GPU in the browser.">
<meta name="viewport" content="width=device-width,initial-scale=1">
<link rel="stylesheet" href="https://fonts.googleapis.com/css2?family=Instrument+Sans:wght@400;500;600;700&display=swap">
<style>
:root{color-scheme:light dark;--wall:light-dark(#c9c8c4,#242423);--panel:light-dark(#f4f3f0,#171716);--ink:light-dark(#171715,#efeeea);--soft:light-dark(#5b5954,#a5a39c);--line:light-dark(#d8d6d0,#33322f);--hot:light-dark(#d42a12,#ff5a3c);--on:light-dark(#fff,#1a0a06)}
:root[data-theme=light]{color-scheme:light}:root[data-theme=dark]{color-scheme:dark}
*{box-sizing:border-box;min-width:0}html,body{height:100%}
body{margin:0;background:var(--wall);color:var(--ink);font:15px/1.45 "Instrument Sans",system-ui,sans-serif;display:grid;grid-template-columns:minmax(0,1fr) 372px;overflow:hidden}
#wall{position:relative;display:grid;place-items:center;padding:28px;height:100vh;height:100dvh;touch-action:none}
canvas{max-width:100%;max-height:calc(100dvh - 104px);display:block;box-shadow:0 2px 3px #0003,0 22px 50px -12px #0008;cursor:crosshair}
#hud{position:absolute;left:28px;right:28px;bottom:14px;display:flex;gap:16px;justify-content:space-between;font-size:13px;color:light-dark(#3b3a36,#a5a39c)}
#msg{position:absolute;inset:auto 28px 50px;background:var(--panel);padding:14px 16px;border-radius:8px}#msg:empty{display:none}
#panel{background:var(--panel);height:100vh;height:100dvh;overflow-y:auto;padding:22px 20px 28px}
h1{font-size:32px;line-height:1.05;letter-spacing:-.03em;margin:0 0 14px;font-weight:700}
h2{font-size:15px;margin:24px 0 8px;font-weight:600}
.row{display:flex;gap:8px;flex-wrap:wrap}
button,.file{font:500 14px/1 inherit;font-family:inherit;color:var(--ink);background:none;border:1px solid var(--line);border-radius:8px;min-height:44px;padding:0 14px;cursor:pointer;display:inline-flex;align-items:center;justify-content:center}
button:hover,.file:hover{border-color:var(--soft)}button[aria-pressed=true]{border-color:var(--ink);box-shadow:inset 0 0 0 1px var(--ink)}
.src{display:grid;grid-template-columns:repeat(3,minmax(0,1fr))}.src .go{grid-column:1/-1}
.go{background:var(--hot);border-color:var(--hot);color:var(--on);font-weight:600}.go:hover{border-color:var(--ink)}
.file input{position:absolute;opacity:0;width:1px;height:1px}:focus-visible,.file:focus-within{outline:2px solid var(--hot);outline-offset:2px}
#paints{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));gap:8px}
#paints button{display:block;padding:0 0 7px;border:0;border-radius:6px;font-size:13px;line-height:1.2;text-align:left;background:none;box-shadow:none}
#paints i{display:block;aspect-ratio:4/3;border-radius:6px;background:url(swatches.jpg) 0 0/400% 300%;margin-bottom:6px}
#paints button[aria-pressed=true]{color:var(--hot);font-weight:600}#paints button[aria-pressed=true] i{outline:3px solid var(--hot);outline-offset:-3px}
#note{color:var(--soft);margin:12px 0 0;min-height:3em}
label.s{display:grid;grid-template-columns:128px minmax(0,1fr) 34px;align-items:center;gap:10px;min-height:38px;font-size:14px}
label.s output{text-align:right;color:var(--soft);font-variant-numeric:tabular-nums;font-size:13px}
input[type=range]{width:100%;height:28px;accent-color:var(--hot);margin:0}
label.p{display:grid;grid-template-columns:128px minmax(0,1fr);align-items:center;gap:10px;min-height:48px;font-size:14px}
select{font:500 16px/1 "Instrument Sans",system-ui,sans-serif;color:var(--ink);background:var(--panel);border:1px solid var(--line);border-radius:8px;height:44px;padding:0 10px;width:100%}
[hidden]{display:none!important}
body.drop #wall::after{content:"Drop to paint it";position:absolute;inset:14px;border:3px dashed var(--hot);border-radius:10px;display:grid;place-items:center;font-size:32px;font-weight:700;background:color-mix(in srgb,var(--wall) 80%,transparent)}
@media(max-width:860px){html,body{height:auto}body{display:block;overflow:visible}#wall{position:sticky;top:0;z-index:2;height:auto;padding:12px 12px 32px;background:var(--wall)}canvas{max-height:44vh}#hud{left:12px;right:12px;bottom:7px}#panel{height:auto;overflow:visible;padding-inline:16px}#note{min-height:0}}
@media(max-width:620px){#hud span:first-child{display:none}}
</style></head><body>
<main id="wall"><canvas id="c" width="1400" height="933" aria-label="Your picture, painted"></canvas><div id="msg" role="status">Mixing paint…</div>
<div id="hud"><span>Drag across the painting to move the light</span><span id="stat"></span></div></main>
<aside id="panel">
<h1>Wet paint</h1>
<div class="row src"><label class="file go">Open image or video<input type="file" id="file" accept="image/*,video/*"></label><button id="cat" data-src="cat.jpg">Cat</button><button id="cup" data-src="coffee.jpg">Cup</button><button id="flower" data-src="flower.mp4">Bloom video</button></div>
<h2>Paint</h2><div id="paints"></div><p id="note"></p>
<h2>Stroke</h2><div id="stroke"></div>
<h2>Surface</h2><div id="surface"></div>
<h2>Second paint</h2>
<label class="p" for="two">Also use<select id="two"></select></label>
<div id="mixer" hidden><label class="p" for="mask">Paint it into<select id="mask"><option value="0">Shadows</option><option value="1">Cool colours</option><option value="2">Quiet areas</option><option value="3">Greyer colours</option><option value="4">Left side</option></select></label><div id="cutBox"></div></div>
<h2>Motion</h2>
<label class="p" for="hold">Repaint rate<select id="hold"><option value="8">8 a second, stop motion</option><option value="12">12 a second, on twos</option><option value="24">24 a second</option></select></label>
<div id="motion"></div>
<h2>Output</h2>
<label class="p" for="res">Detail<select id="res"><option value="1000">Fast, 1000 px</option><option value="1400">Normal, 1400 px</option><option value="2400">Fine, 2400 px</option></select></label>
<div class="row"><button id="reset">Reset paint</button><button id="png" hidden>Save picture</button><button id="rec" hidden>Record video</button></div>
</aside>
<script src="engine.js"></script><script src="media.js"></script><script src="app.js"></script>
</body></html>
~~~~

</details>

## Appendix B: craft source, parked

The rework in these files was never rendered.

<details>
<summary><code>crafts_media.js</code></summary>

~~~~js
/* The media. Each one is a small recipe: how marks are shaped and what they are made of.
   kind 'cell'  : marks tile the picture (stones, beads, coils). frag sees l (local coords), e (px to the edge), s (px size), col, r (4 randoms), an (angle)
   kind 'mark'  : marks overlap (stitches, feathers, fibres). place() sets size and angle, frag draws one mark
   kind 'field' : the whole sheet at once
   Units are 1/1400 of the long side, so a look holds at any resolution. */
'use strict';
window.MEDIA = [
{ id: 'thread', name: 'Thread painting', note: 'Silk needle painting. Long and short stitches follow the form, and the sheen turns with the light.',
  kind: 'mark', unit: 4.6, knob: ['Stitch length', .45], detail: .6, relief: 1, lock: .7, area: 44, areaK: k => .35 + k * 1.4,
  layers: [{ m: 1.5, cov: 2.6 }, { m: 1, cov: 3 }, { m: .62, cov: 3.2 }],
  back: `Mat medium(){vec2 q=px/max(uU*.55,2.);float a=sin(q.x*PI)*sin(q.y*PI);vec3 c=src(px,8.)*.8+vec3(.08,.075,.065);
   Mat m=m0(c*(.75+.25*abs(a)));m.h=abs(a)*1.2-2.;return m;}`,
  place: `void place(){float d=detail(pos);if(uLay>1.5&&d<.35*uDet+r.x*.3)keep=0.;if(uLay<.5&&d>.75)keep=0.;
   hs=vec2(sz*(6.+10.*r.y)*(.35+uK*1.4)*mix(1.,.6,d*uDet),sz*.62);ang+=(r.z-.5)*.32;bend=(r.x-.5)*.12;}`,
  frag: `Mat medium(){float v=vL.y/vS.y,u=abs(vL.x/vS.x);if(abs(v)>1.)discard;float c=sqrt(1.-v*v),end=smoothstep(1.,1.-1.6*vS.y/vS.x-.04,u);
   float tw=sin(vL.x/vS.y*1.15+v*1.9+vR.x*6.),fi=vn(vec2(vL.x*.09,v*5.+vR.y*50.));
   Mat m=m0(vC*(1.+(vR.y-.5)*.2)*(.86+.14*tw*c+.12*(fi-.5))*(.72+.28*c));
   m.h=vZ*vS.y*.5+vS.y*(1.05*c+tw*.1)*end-(1.-end)*vS.y*.5;m.t=rot(vA+.22*c)*vec2(1,0);m.an=.9;m.gl=.62;return m;}` },

{ id: 'feather', name: 'Feather mosaic', note: 'After amantecayotl, the Aztec featherwork that nearly died out. Barbs, quills and a little iridescence.',
  kind: 'mark', unit: 19, knob: ['Iridescence', .45], detail: .8, relief: 1, lock: .75, area: 8,
  layers: [{ m: 1.35, cov: 3.2 }, { m: .85, cov: 3 }, { m: .5, cov: 3 }],
  back: `Mat medium(){Mat m=m0(src(px,6.)*.6);m.h=-4.;return m;}`,
  place: `void place(){float d=detail(pos);if(uLay>1.5&&d<.42)keep=0.;if(uLay>.5&&uLay<1.5&&d<.16)keep=0.;
   hs=sz*vec2(2.1,.92)*(.8+.4*r.y);vec2 g=rot(ang)*vec2(1,0);if(dot(g,vec2(.25,-1.))<0.)ang+=PI;ang+=(r.z-.5)*.5;bend=(r.x-.5)*.22;
   rank=clamp(mix(r.w,pos.y/uR.y,.8),0.,1.);}`,
  frag: `Mat medium(){vec2 q=vL/vS;float x=q.x,side=sign(vL.y),y=abs(vL.y);
   float wd=vS.y*pow(max(1.-x*x,0.),.55)*(x>0.?1.:mix(.72,1.,smoothstep(-1.,0.,x)));
   float bc=vL.x-y*1.25;float bk=floor(bc/(vS.x*.13));float sp=hi(int(bk)+400,int(vR.x*9999.)+int(side)).x;
   wd*=1.-.28*smoothstep(.72,1.,sp)-.05*vn(vec2(bc*.8,vR.y*90.));
   if(y>wd)discard;float down=smoothstep(-.35,-.85,x);
   float fq=PI*2./max(vS.y*.1,2.6);float b=sin(bc*fq+down*3.*vn(px*.4)+2.2*vn(vec2(bc*.12,y*.25)+vR.xy*50.))*(.35+.65*vn(vec2(bc*.3,y*.12)+vR.zw*30.));float ra=smoothstep(vS.y*.05+.5,vS.y*.03,y)*smoothstep(.95,.7,x);
   vec3 c=mix(vC,src(px,vS.y*.35),.5);c*=.93+.09*b;c*=mix(1.,.72,down);c*=1.+.1*sin(x*7.+vR.z*6.);c=mix(c,c*.55+vec3(.42,.38,.3),ra*.75);
   Mat m=m0(c);m.h=(x+1.)*vS.y*.42+vS.y*.3*(1.-pow(y/max(wd,.1),2.))+b*vS.y*.008+ra*vS.y*.12;
   vec2 t=normalize(vec2(.62,side*.78));m.t=rot(vA)*mix(t,vec2(1,0),ra);m.an=.65;m.gl=.5;m.ir=uK*(1.-down)*(1.-ra);return m;}` },

{ id: 'quill', name: 'Paper quilling', note: 'Thin strips of paper stood on edge, coiled and pinched to fill every shape. All shadow.',
  kind: 'cell', unit: 50, knob: ['Coil tightness', .5], detail: 1, relief: 1, lock: .8, reach: 2.2, cw: 2.5,
  frag: `Mat medium(){float d=length(l)*s,R=d+e+.01,rho=d/R,kind=r.w;float w=max(uU*.02,.85);
   float gm=mix(.6,1.35,r.x),pitch=uU*mix(.24,.1,uK)*(.8+.5*r.y);if(kind<.22)pitch=w*2.9; // tight solid coil
   float n=max(2.,floor(s*.5/pitch+.5)),th=atan(l.y,l.x)/(2.*PI);
   float ph=pow(rho,gm)*n+(r.z>.5?th:-th);if(kind>.8){ph=(l.x*(r.y-.5)+l.y*l.y*1.6+l.x*l.x*.5)*s/pitch*1.5+r.x;gm=1.;} // stacked leaves
   float g=kind>.8?1.5/pitch*(.35+abs(l.y)*2.4+abs(l.x)*.6):n*gm*pow(max(rho,.03),gm-1.)/R;
   float x=abs(fract(ph)-.5)/g,wall=1.-smoothstep(w,w+1.,x);if(kind<=.8&&rho*n<.5)wall=0.;wall=max(wall,1.-smoothstep(w*1.7,w*1.7+1.,e));
   float turn=hi(id,int(floor(ph))+60).x,near=smoothstep(w,w+pitch*.45,min(x,max(e-w,0.)));
   vec3 c=mix(col,src(px,uU*.12),.5),strip=c*(1.02+.34*(turn-.5))+.03,fl=c*(.3+.42*near);
   Mat m=m0(mix(fl,strip,wall));m.h=wall*uU*.2*(.75+.5*r.y)+fbm(px*.5)*.4;m.gl=.1;m.ss=.2*wall;m.ao=mix(.75,1.,wall);return m;}` },

{ id: 'mosaic', name: 'Smalti mosaic', note: 'Byzantine glass. Stones run along the contours, each set at its own tilt so the wall glitters.',
  kind: 'cell', unit: 16.5, knob: ['Gold leaf', .25], detail: .75, relief: 1, lock: .8, met: 1, asp: 1.06, reach: 1.7,
  frag: `Mat medium(){vec2 q=abs(l+(r.zw-.5)*.05);float ch=(vn(l*7.+r.xy*90.)-.5)*.09;float d=min(e*.95,(.52+ch-max(q.x+q.y*(r.x-.5)*.16,q.y+q.x*(r.y-.5)*.16))*s);
   float g=.02*s+.75,on=smoothstep(g-.8,g+.8,d);vec3 mort=mix(vec3(.5,.47,.43),col,.45)*(.55+.3*fbm(px*.9));
   float ck=fbm(l*vec2(5.,2.)+r.zw*70.);vec3 c=mix(col,src(px,s*.4),.25)*(1.+(r.z-.5)*.26+(ck-.5)*.22);
   float gold=step(r.w,uK)*smoothstep(-.02,.14,col.r-col.b+uK*.12)*on;
   Mat m=m0(mix(mort,c,on));m.h=on*(s*.16+dot(l,r.xy-.5)*s*.42+(ck-.5)*s*.035+min(d-g,s*.09)*.8)+(1.-on)*fbm(px*.35)*s*.07;
   m.gl=mix(.05,.86,on);m.mt=gold*.85;m.ss=on*.35*(1.-gold);return m;}` },

{ id: 'bead', name: 'Beads in wax', note: 'Huichol chaquira work. Every bead is pressed by hand into beeswax with its hole up.',
  kind: 'cell', unit: 15, knob: ['Pearl finish', .3], detail: .5, relief: 1, lock: .9, met: 1, asp: 1, reach: 1.7,
  frag: `Mat medium(){vec2 q=l*rot(r.x*6.)*vec2(1.,1.+.14*r.y);float R=length(q),lim=e/s;float o=min(.5-R,lim+.03);float on=smoothstep(.0,.06,o);
   float ho=length(q-(r.zw-.5)*.12);float tor=sqrt(max(.0001,.036-pow(ho-.3,2.)));float hole=smoothstep(.135,.085,ho);
   vec3 wax=mix(vec3(.42,.27,.1),col,.35)*(.5+.3*fbm(px*.3));
   vec3 c=col*(1.+(r.y-.5)*.16);c=mix(c,c*.28,hole);Mat m=m0(mix(wax,c,on));m.h=on*(tor*1.7+dot(q,r.zw-.5)*.25)*s-hole*s*.12;
   m.gl=mix(.35,.93,on*(1.-hole));m.ss=on*.6;m.ir=on*(1.-hole)*step(r.z,uK*1.2)*.9;m.t=normalize(q+1e-4);m.ao=mix(1.,.6,hole);return m;}` },

{ id: 'clay', name: 'Plasticine', note: 'Thumbed pellets, half mixed colour, real looking fingerprints. On video it boils like claymation.',
  kind: 'cell', unit: 30, knob: ['Fingerprints', .6], detail: 1, relief: 1, lock: .7, cw: 5, reach: 2.2,
  frag: `Mat medium(){vec2 w=vec2(fbm(px/s*1.6+r.xy*9.),fbm(px/s*1.6+r.zw*9.+4.))-.52;
   vec3 c=mix(col,src(px+w*s*.9,s*.16),.55);float sm=fbm(l*rot(r.x*3.)*vec2(2.,13.)+r.y*40.);c*=.95+.12*sm;
   vec2 q=l*rot(r.z*6.28)+(r.xy-.5)*.35;float wh=length(q*vec2(1.,.62)+vec2(0,.12))+.05*vn(q*5.+r.x*20.);
   float ridge=sin(wh*2.*PI*s/max(uU*.105,3.));float pr=smoothstep(.52,.2,length(q*vec2(1.15,.8)))*step(.25,r.w)*smoothstep(0.,s*.14,e)*(.55+.6*vn(q*7.));
   float dome=1.-exp(-e/(s*.13));Mat m=m0(c);
   m.h=s*(.2*dome*(.75+.5*r.y)+.05*fbm(px/s*3.)+.07*dot(l,r.zw-.5)*2.)-pr*s*.035+ridge*pr*uK*uU*.014;
   m.gl=.36+.1*sm;m.ss=.55;m.ao=.78+.22*dome;return m;}` },

{ id: 'straw', name: 'Straw marquetry', note: 'Split rye straw, ironed flat and laid by grain direction. Same colour, different light in every piece.',
  kind: 'cell', unit: 40, knob: ['Grain contrast', .6], detail: 1, relief: .7, lock: .6, cw: 7, reach: 2.4,
  frag: `Mat medium(){float a=floor((an+r.x*1.7*uK)/(PI/8.)+.5)*PI/8.;vec2 q=px*rot(a);float w=max(uU*.13,3.);float k=floor(q.y/w),f=fract(q.y/w);
   vec4 h=hi(int(k)+5000,id);float fb=vn(vec2(q.x*.02+h.y*50.,q.y*1.3))*.6+vn(vec2(q.x*.05,q.y*2.6+h.x*9.))*.4;
   float node=smoothstep(.985,1.,sin(q.x*.012+h.z*40.));vec3 c=mix(col,src(px,uU*.1),.6);
   c*=.86+.3*(h.x-.5)*.8+.24*(fb-.4);c=mix(c,c*.6,node);float j=smoothstep(0.,.14,min(f,1.-f));float seam=smoothstep(.0,1.,e);
   Mat m=m0(c*mix(.7,1.,j)*mix(.72,1.,seam));m.h=(sqrt(max(0.,1.-pow(f*2.-1.,2.)))*.9+fb*.6)*w*.16;
   m.t=rot(a+(h.y-.5)*.12)*vec2(1,0);m.an=1.;m.gl=.74;return m;}` },

{ id: 'enamel', name: 'Cloisonné', note: 'Gold wire bent around each colour, then flooded with enamel and fired.',
  kind: 'cell', unit: 36, knob: ['Wire', .35], detail: 1, relief: 1, lock: .8, cw: 9, merge: .1, reach: 2.4,
  frag: `Mat medium(){float w=uU*(.02+.07*uK)+.6;float on=1.-smoothstep(w-.6,w+.6,e);float x=e/w;
   float deep=1.-exp(-max(e-w,0.)/(uU*.13));vec3 c=src(px,uU*.3);
   float gr=fbm(px*.22+r.xy*30.);c*=mix(.62,1.06,deep)*(.93+.14*gr);vec2 bq=px/(uU*.17);vec4 b=hp(bq);float bb=length(fract(bq)-.3-.4*b.xy);
   float bub=step(.86,b.z)*smoothstep(.12,.05,bb);c=mix(c,c*1.35+.04,bub*.6);
   Mat m=m0(mix(c,vec3(.93,.68,.3),on));m.h=mix(uU*.05*(1.-deep)+gr*.35,uU*.055+w*.8*sqrt(max(0.,1.-x*x)),on);
   m.gl=mix(.97,.8,on);m.mt=on*.95;m.ss=.3*(1.-on);return m;}` },

{ id: 'felt', name: 'Needle felt', note: 'Dyed wool, stabbed until it holds. Loose fibres catch the light at the edges.',
  kind: 'mark', unit: 2, seg: 7, knob: ['Loose fibre', .4], detail: .5, relief: 1, lock: .85, area: 52,
  layers: [{ m: 1.5, cov: 3 }, { m: 1, cov: 3.4 }, { m: .7, cov: 2.4 }],
  back: `Mat medium(){Mat m=m0(src(px,5.)*(.75+.3*fbm(px*.35)));m.h=fbm(px*.045)*9.;return m;}`,
  place: `void place(){float d=detail(pos);hs=vec2(sz*(10.+16.*r.y)*mix(1.,.45,d*uDet),max(sz*.36,.62));
   ang+=(r.z-.5)*(.7+uK*2.)*mix(1.,.55,d);bend=(r.x-.5)*(.6+uK*1.6);if(uLay>1.5&&r.w>.35+uK*.65)keep=0.;}`,
  frag: `Mat medium(){float v=vL.y/vS.y,u=abs(vL.x/vS.x);if(u>1.-.3*vR.y)discard;float c=sqrt(max(0.,1.-v*v));
   Mat m=m0(vC*(.9+.24*vR.x*vR.x+.08*vR.z)*(.9+.1*c));float tuft=fbm(px*.045)*9.;
   m.h=tuft+vZ*1.3+c*vS.y*.55-u*u*1.2;m.gl=.05;m.ss=.7;m.t=rot(vA)*vec2(1,0);m.an=.25;return m;}` },

{ id: 'rug', name: 'Tufted rug', note: 'Loops of two ply wool punched through canvas in rows that chase the shape.',
  kind: 'cell', unit: 15, knob: ['Pile', .5], detail: .5, relief: 1, lock: .9, met: 1, asp: 1.38, reach: 2.2,
  frag: `Mat medium(){vec2 q=l*rot((r.x-.5)*.5)+(r.zw-.5)*vec2(.12,.05);float wob=(vn(q*6.+r.xy*40.)-.5)*.16;vec2 k=q*vec2(1.18,2.25);float R=dot(k,k)+wob;
   float dome=sqrt(max(0.,1.-R*.92));float v=k.y,ply=sin(q.x*7.5+v*1.5+r.y*6.28);
   vec2 g=vec2(q.x*3.-v*.6,q.x*7.+v*5.);float fi=vn(g*vec2(1.2,3.2)+r.zw*60.)*.6+vn(px*vec2(.8)+r.x*9.)*.4;
   vec3 c=mix(col,src(px,s*.4),.35)*(1.+(r.z-.5)*.2)*(.9+.07*ply)*(.8+.42*fi)*(.42+.58*smoothstep(0.,.6,dome));
   Mat m=m0(c);m.h=s*(.2+.6*uK)*dome+s*.05*ply*dome+fi*1.3+(r.y-.5)*s*.12;m.gl=.05;m.ss=.7;m.ao=mix(.4,1.,smoothstep(0.,.6,dome));return m;}` },

{ id: 'torn', name: 'Torn washi', note: 'Chigiri-e. Dyed mulberry paper torn by hand, white fibre showing along every rip.',
  kind: 'mark', unit: 27, knob: ['Torn edge', .5], detail: 1, relief: 1, lock: .6, area: 5.5,
  layers: [{ m: 2, cov: 3 }, { m: 1.2, cov: 2.4 }, { m: .7, cov: 2 }, { m: .42, cov: 1.7 }],
  back: `Mat medium(){return m0(src(px,20.));}`,
  place: `void place(){float d=detail(pos);if(uLay>2.5&&d<.5)keep=0.;if(uLay>1.5&&d<.25)keep=0.;if(uLay>.5&&uLay<1.5&&d<.06)keep=0.;if(uLay<.5&&d>.8)keep=0.;
   hs=sz*vec2(1.35+.5*r.y,1.);ang+=(r.z-.5)*.5;}`,
  frag: `Mat medium(){float S=vS.y,d=1e9,sd=0.;for(int i=0;i<6;i++){vec4 h=hi(i+int(vR.x*99999.),i);float a=(float(i)+h.x*.7)*PI/3.;vec2 n=vec2(cos(a),sin(a));
    float k=S*mix(.62,.86,h.y)*length(n*vec2(vS.x/S,1.))-dot(vL,n);if(k<d){d=k;sd=h.z;}}
   vec2 q=vL+vR.xy*900.;d+=(fbm(q*3.2/S)-.5)*S*.26+(vn(q*.45)-.5)*2.2+(vn(q*1.1)-.5)*1.4;if(d<0.)discard;
   float rim=S*uK*.75*pow(sd,2.2)*(.3+1.2*vn(q*1.7/S+40.))+.8;float dye=smoothstep(rim-1.,rim+1.+rim*.35,d+(vn(q*.8)-.5)*2.5);
   vec2 k=q*rot(vn(q*.02)*5.);float fib=smoothstep(.8,.95,vn(k*vec2(.05,.9)))*.8+smoothstep(.84,.97,vn(k.yx*vec2(.06,1.1)+9.))*.6;
   vec3 c=mix(vC,src(px,S*.5),.3)*(.95+.12*fbm(q*.12)+.04*(vn(q*.9)-.5));c=mix(c,c*.7+.3,fib*.3);vec3 w=mix(vec3(.95,.93,.88),vC,.38)*(.9+.12*vn(q));
   Mat m=m0(mix(w,c,dye));m.h=vZ*3.+min(d*.6,2.4)+dye*.5+fib*.5+fbm(q*.5)*1.1+dot(vL/S,vR.zw-.5)*2.;m.gl=.04;m.ss=.35;return m;}` },

{ id: 'marble', name: 'Combed marbling', note: 'Ebru. The picture is floated on size, raked with a comb, then lifted off on paper.',
  kind: 'field', unit: 30, knob: ['Comb depth', .5], detail: .5, relief: .5, lock: .5,
  back: `float tine(float x,float w){float f=abs(fract(x/w)-.5)*w;return exp(-f/(w*.13));}
   Mat medium(){float U=uU,k=(.25+1.5*uK);vec2 p=px;float d=detail(px);float calm=mix(1.,.45,d*uDet);
   vec2 wv=vec2(fbm(p/U*.18),fbm(p/U*.18+9.))-.5;p+=wv*U*1.4*calm;
   float row=floor(p.x/U);p.y-=tine(p.x,U)*U*k*1.15*calm*(.85+.3*hi(int(row),4).x);
   p.x+=tine(p.y+U*.5,U*2.6)*U*k*.55*calm*(mod(floor((p.y+U*.5)/(U*2.6)),2.)*2.-1.);
   p.y+=tine(p.x+U*.5,U*2.)*U*k*.5*calm;
   vec2 q=p+(vec2(fbm(p/U*.9),fbm(p/U*.9+5.))-.5)*U*.7;float b=q.y/(U*.36),i=floor(b),f=fract(b);vec4 h=hi(int(i)+900,2);
   vec3 c=src(mix(px,p,.75),2.),c2=src(vec2(p.x,(i+.5)*U*.36+(p.y-q.y)),U*.2);c=mix(c,c2,.45);
   float t=vn(vec2(p.x/(U*4.)+h.x*90.,i*17.));c*=.8+.42*t;c=mix(c,c*.5+.5,smoothstep(.66,.7,vn(vec2(p.x/(U*5.)+h.y*70.,i*7.)))*.7);c=mix(c,c*.35,smoothstep(.72,.76,vn(vec2(p.x/(U*5.)+h.z*50.,i*11.)))*.7);
   float vein=smoothstep(.09,.0,min(f,1.-f));c=mix(c,c*.62,vein*.7);
   vec2 g=p/(U*.5);float st=1e9;for(int y=-1;y<=1;y++)for(int x=-1;x<=1;x++){vec2 o=floor(g)+vec2(x,y);vec4 z=hp(o+50.);if(z.z>.72)st=min(st,length(g-o-z.xy)/(.12+.2*z.w));}
   c=mix(c,src(px,U*.5)*1.1+.08,smoothstep(1.,.86,st)*.75);c*=.97+.06*vn(px*.9);
   Mat m=m0(c);m.h=fbm(px*.6)*1.3+vein*.2;m.gl=.3;return m;}` },

{ id: 'scratch', name: 'Scratchboard', note: 'Black ink over coloured clay, cut back with a blade. Light areas are simply cut more.',
  kind: 'mark', unit: 3.4, seg: 4, knob: ['Cross cutting', .4], detail: .7, relief: 1, lock: .35, area: 26,
  layers: [{ m: 1.15, cov: 1.5 }, { m: 1, cov: 1.9 }, { m: .75, cov: 2.4 }],
  back: `Mat medium(){Mat m=m0(vec3(.035,.034,.04)+.02*fbm(px*.2));m.h=fbm(px*.09)*1.2;m.gl=.42;return m;}`,
  place: `void place(){float d=detail(pos);vec3 c=src(pos,3.);float t=pow(lum(c),1.25);if(uLay>1.5&&d<.3)keep=0.;
   hs=vec2(sz*(7.+9.*r.y)*mix(1.,.5,d*uDet),sz*mix(.1,.78,t));ang+=(r.z-.5)*.16;if(uLay>.5&&uLay<1.5&&r.x<uK)ang+=1.15;
   if(t<.035+r.w*.12)keep=0.;bend=(r.x-.5)*.14;}`,
  frag: `Mat medium(){float x=vL.x/vS.x;float w=vS.y*pow(max(0.,1.-x*x),.6)*(.8+.35*vn(vec2(vL.x*.35,vR.x*90.)));if(w<.35||abs(vL.y)>w)discard;float v=vL.y/w;
   float mx=max(vC.r,max(vC.g,vC.b));vec3 c=vC/max(mx,.05)*mix(mx,1.,.55);c*=.9+.16*vn(vec2(vL.x*.15,vL.y*2.+vR.y*70.));
   Mat m=m0(c);m.h=fbm(px*.09)*1.2-(1.-v*v)*vS.y*.9;m.gl=.05;return m;}` },
];
~~~~

</details>

<details>
<summary><code>crafts_engine.js</code></summary>

~~~~js
/* Handmade engine. WebGL2, no dependencies.
   source image or video -> flow field -> marks laid by one medium -> relief buffers -> one lighting pass.
   A medium never invents colour. It decides shape, height, gloss, grain. Colour is sampled from the source. */
'use strict';
const SW = 160, SH = 160, MAXN = SW * SH;       // site texture (cell based media)

const HEAD = `#version 300 es
precision highp float;precision highp int;precision highp sampler2D;
uniform vec2 uR;uniform float uU,uDet,uFlow,uK,uBoil,uTick;
uniform sampler2D tSrc,tFlow;
#define PI 3.14159265
uvec4 pcg(uvec4 v){v=v*1664525u+1013904223u;v.x+=v.y*v.w;v.y+=v.z*v.x;v.z+=v.x*v.y;v.w+=v.y*v.z;v^=v>>16u;
 v.x+=v.y*v.w;v.y+=v.z*v.x;v.z+=v.x*v.y;v.w+=v.y*v.z;return v;}
vec4 hi(int a,int b){return vec4(pcg(uvec4(uint(a),uint(b),uint(a)^77u,9u)))*(1./4294967295.);}
vec4 hp(vec2 p){ivec2 i=ivec2(floor(p));return hi(i.x+i.y*7919,i.y);}
float vn(vec2 p){vec2 i=floor(p),f=p-i;f=f*f*(3.-2.*f);
 return mix(mix(hp(i).x,hp(i+vec2(1,0)).x,f.x),mix(hp(i+vec2(0,1)).x,hp(i+vec2(1,1)).x,f.x),f.y);}
float fbm(vec2 p){return vn(p)*.5+vn(p*2.03+7.)*.27+vn(p*4.1+3.)*.15+vn(p*8.3+1.)*.08;}
mat2 rot(float a){float c=cos(a),s=sin(a);return mat2(c,s,-s,c);}
vec3 src(vec2 p,float w){return textureLod(tSrc,p/uR,log2(max(w*float(textureSize(tSrc,0).x)/uR.x,1.))).rgb;}
vec2 ax(vec2 p){vec2 f=texture(tFlow,p/uR).xy;f=mix(vec2(cos(1.),sin(1.)),f,uFlow);return f/(length(f)+1e-5);}
float fang(vec2 p){vec2 f=ax(p);return .5*atan(f.y,f.x);}
float detail(vec2 p){return texture(tFlow,p/uR).w;}
float lum(vec3 c){return dot(c,vec3(.299,.587,.114));}
float sizeAt(float d){return mix(1.,mix(1.45,.5,d),uDet);}
`;
const FS = `#version 300 es
void main(){vec2 p=vec2((gl_VertexID<<1)&2,gl_VertexID&2);gl_Position=vec4(p*2.-1.,0,1);}`;

const GOUT = `
layout(location=0) out vec4 o0;layout(location=1) out vec4 o1;layout(location=2) out vec4 o2;
struct Mat{vec3 c;float gl,h;vec2 t;float an,mt,ss,ir,ao;};
Mat m0(vec3 c){return Mat(c,.1,0.,vec2(1,0),0.,0.,0.,0.,1.);}
void put(Mat m){o0=vec4(m.c,m.gl);o1=vec4(m.h,m.t,m.an);o2=vec4(m.mt,m.ss,m.ir,m.ao);}
`;

const P = {
tensor: HEAD + `out vec4 o;void main(){vec2 p=gl_FragCoord.xy*uU;float w=uU;
 vec3 a=src(p+vec2(-w,-w),w),b=src(p+vec2(0,-w),w),c=src(p+vec2(w,-w),w),d=src(p+vec2(-w,0),w),
 e=src(p+vec2(w,0),w),f=src(p+vec2(-w,w),w),g=src(p+vec2(0,w),w),h=src(p+vec2(w,w),w);
 vec3 x=(c+2.*e+h-a-2.*d-f)*.25,y=(f+2.*g+h-a-2.*b-c)*.25;
 float E=dot(x,x),G=dot(y,y),F=dot(x,y),m=sqrt(E+G);o=vec4(-(E-G),-2.*F,E+G,E+G)/(m+1e-4);}`,
blur: HEAD + `uniform sampler2D tA;uniform vec2 uD;out vec4 o;void main(){ivec2 s=textureSize(tA,0);vec4 a=vec4(0);float n=0.;
 for(int i=-8;i<=8;i++){float w=exp(-float(i*i)/28.);a+=w*texture(tA,(gl_FragCoord.xy+uD*float(i))/vec2(s));n+=w;}o=a/n;}`,
flow: HEAD + `uniform sampler2D tA,tB;out vec4 o;void main(){vec2 uv=gl_FragCoord.xy/vec2(textureSize(tA,0));
 vec4 f=texture(tA,uv),c=texture(tB,uv);vec2 q=uv*uR/max(uR.x,uR.y);
 float n=(vn(q*2.5+3.)+.5*vn(q*5.))*5.;
 vec2 v=f.xy+c.xy*.7+vec2(cos(n),sin(n))*.018;
 o=vec4(v/(length(v)+1e-5),length(f.xy)/(f.z+1e-4),smoothstep(.02,.26,f.z*.7+c.z*.3));}`,
linear: HEAD + `out vec4 o;void main(){o=vec4(pow(src(gl_FragCoord.xy,1.),vec3(2.2)),1);}`,

/* Weighted, oriented, optionally colour aware Voronoi by z-buffer (Hausner 2001 with SLIC's colour term) */
vorV: HEAD + `uniform sampler2D tSite;uniform float uReach,uSc,uJit;flat out vec4 vS;flat out int vI;flat out vec3 vC;uniform sampler2D tCol;
void main(){int id=gl_InstanceID;ivec2 t=ivec2(id%${SW},id/${SW});vS=texelFetch(tSite,t,0);vI=id;
 vec4 k=texelFetch(tCol,t,0);vC=k.a>0.?k.rgb/k.a:src(vS.xy,uU*.4);
 vec4 j=hi(id,int(uTick)+31);vS.xy+=(j.xy-.5)*uJit*uU*.5;vS.w+=(j.z-.5)*uJit*.8;
 vec2 c=vec2(gl_VertexID&1,gl_VertexID>>1)*2.-1.;vec2 p=vS.xy+c*uU*vS.z*uReach;gl_Position=vec4(p/uR*2.-1.,0,1);}`,
vorF: HEAD + `uniform float uReach,uSc,uMet,uAsp,uCW;flat in vec4 vS;flat in int vI;flat in vec3 vC;out vec4 o;
void main(){vec2 p=gl_FragCoord.xy*uSc,l=(p-vS.xy)*rot(vS.w)/(uU*vS.z);
 float d=uMet>.5?max(abs(l.x)/uAsp,abs(l.y)*uAsp):length(l);
 if(uCW>0.){vec3 c=src(p,uU*.2)-vC;d=sqrt(d*d+uCW*dot(c,c));}
 gl_FragDepth=min(d/(uReach*2.),1.);o=vec4(float(vI),l,d);}`,
accV: HEAD + `uniform sampler2D tId,tSite;uniform float uSc;out vec4 a,b;
void main(){ivec2 s=textureSize(tId,0);ivec2 q=ivec2(gl_VertexID%s.x,gl_VertexID/s.x);vec4 I=texelFetch(tId,q,0);
 gl_PointSize=1.;if(I.x<0.){gl_Position=vec4(9,9,0,1);a=b=vec4(0);return;}
 int id=int(I.x+.5);ivec2 t=ivec2(id%${SW},id/${SW});vec4 S=texelFetch(tSite,t,0);vec2 p=(vec2(q)+.5)*uSc;
 float k=sizeAt(detail(p)),w=1./(k*k);a=vec4((p-S.xy)/uU*w,w,1);b=vec4(src(p,uSc),1);
 gl_Position=vec4((vec2(t)+.5)/vec2(${SW},${SH})*2.-1.,0,1);}`,
accF: HEAD + `in vec4 a,b;layout(location=0) out vec4 o;layout(location=1) out vec4 q;void main(){o=a;q=b;}`,
upd: HEAD + `uniform sampler2D tSite,tSum;uniform float uRelax;out vec4 o;void main(){ivec2 t=ivec2(gl_FragCoord.xy);
 vec4 S=texelFetch(tSite,t,0),a=texelFetch(tSum,t,0);vec2 p=S.xy;if(a.w>.5)p+=a.xy/a.z*uU*uRelax;
 p=clamp(p,vec2(0),uR);float g=fang(p);g+=PI*floor((S.w-g)/PI+.5);o=vec4(p,mix(S.z,sizeAt(detail(p)),.5),g);}`,
maj: HEAD + `uniform sampler2D tId,tSite;uniform float uRad;out vec4 o;void main(){ivec2 q=ivec2(gl_FragCoord.xy),m=textureSize(tId,0)-1;
 float v[17];v[0]=texelFetch(tId,q,0).x;for(int i=1;i<17;i++){float a=float(i)*2.39996,t=sqrt(float(i)/16.)*uRad;v[i]=texelFetch(tId,clamp(q+ivec2(round(vec2(cos(a),sin(a))*t)),ivec2(0),m),0).x;}
 float b=v[0];int bn=0;for(int i=0;i<17;i++){int n=0;for(int j=0;j<17;j++)n+=v[i]==v[j]?1:0;if(n>bn){bn=n;b=v[i];}}
 int id=int(b+.5);vec4 S=texelFetch(tSite,ivec2(id%${SW},id/${SW}),0);o=vec4(b,(gl_FragCoord.xy-S.xy)*rot(S.w)/(uU*S.z),1);}`,
jf0: HEAD + `uniform sampler2D tId,tCol;uniform float uMerge;out vec4 o;
bool cut(float a,float b){if(a==b)return false;if(uMerge<=0.)return true;int i=int(a+.5),j=int(b+.5);
 vec4 x=texelFetch(tCol,ivec2(i%${SW},i/${SW}),0),y=texelFetch(tCol,ivec2(j%${SW},j/${SW}),0);
 return distance(x.rgb/max(x.a,1.),y.rgb/max(y.a,1.))>uMerge*(.35+1.3*hi(min(i,j),max(i,j)).x);}
void main(){ivec2 q=ivec2(gl_FragCoord.xy),m=textureSize(tId,0)-1;
 float a=texelFetch(tId,q,0).x,b=texelFetch(tId,min(q+ivec2(1,0),m),0).x,c=texelFetch(tId,min(q+ivec2(0,1),m),0).x;
 o=vec4(-1e4);if(cut(a,b))o=vec4(gl_FragCoord.xy+vec2(.5,0),0,0);else if(cut(a,c))o=vec4(gl_FragCoord.xy+vec2(0,.5),0,0);}`,
jf: HEAD + `uniform sampler2D tA;uniform int uStep;out vec4 o;void main(){ivec2 q=ivec2(gl_FragCoord.xy),m=textureSize(tA,0)-1;
 float b=1e9;vec2 r=vec2(-1e4);for(int j=-1;j<=1;j++)for(int i=-1;i<=1;i++){vec2 s=texelFetch(tA,clamp(q+ivec2(i,j)*uStep,ivec2(0),m),0).xy;
 float d=distance(s,gl_FragCoord.xy);if(d<b){b=d;r=s;}}o=vec4(r,0,0);}`,

cell: m => HEAD + GOUT + `uniform sampler2D tId,tJf,tSite,tCol;
vec2 px,l;float s,e,an;vec3 col;vec4 r;int id;
float edge(vec2 o){return distance(texelFetch(tJf,clamp(ivec2(px+o),ivec2(0),textureSize(tJf,0)-1),0).xy,px+o);}
${m}
void main(){px=gl_FragCoord.xy;vec4 I=texelFetch(tId,ivec2(px),0);if(I.x<0.){put(m0(src(px,4.)));return;}
 id=int(I.x+.5);ivec2 t=ivec2(id%${SW},id/${SW});vec4 S=texelFetch(tSite,t,0),k=texelFetch(tCol,t,0);
 l=I.yz;s=uU*S.z;an=S.w;col=k.a>0.?k.rgb/k.a:src(px,s*.5);r=hi(id,5);
 e=edge(vec2(0));if(e<uU*.5){float a=e;for(int i=0;i<8;i++){float t=float(i)*PI/4.;a+=edge(vec2(cos(t),sin(t))*(i%2==0?1.:2.4));}e=max(0.,a/9.-.55);}
 put(medium());}`,
field: m => HEAD + GOUT + `vec2 px;${m}
void main(){px=gl_FragCoord.xy;put(medium());}`,
markV: m => HEAD + `uniform vec2 uGrid;uniform float uLay,uNL,uM;uniform int uSeg;
flat out vec4 vR;flat out vec3 vC;flat out vec2 vS;flat out float vA,vZ;out vec2 vL;
vec4 r;vec2 pos,hs;float ang,rank,bend,keep,sz;
${m}
void main(){int id=gl_InstanceID;r=hi(id,int(uLay)*13+3);vec4 j=hi(id,int(uTick)+91),q=hi(id,int(uLay)+57);
 pos=(vec2(id%int(uGrid.x),id/int(uGrid.x))+q.xy)/uGrid*uR*1.06-uR*.03;
 pos+=(j.xy-.5)*uBoil*uU*3.;sz=uU*uM;ang=fang(pos)+(j.z-.5)*uBoil*.7;rank=r.w;bend=0.;keep=1.;hs=vec2(sz);
 place();if(keep<.5){gl_Position=vec4(9,9,9,1);return;}
 int row=gl_VertexID>>1;float u=float(row)/float(uSeg)*2.-1.,v=float(gl_VertexID&1)*2.-1.;
 vec2 L=vec2(u*hs.x,v*hs.y);vL=L;L.y+=bend*(u*u-.33)*hs.x;
 vR=r;vC=src(pos,max(hs.y*1.6,1.));vS=hs;vA=ang;vZ=uLay+rank;
 vec2 p=pos+rot(ang)*L;gl_Position=vec4(p/uR*2.-1.,1.-2.*(uLay+rank+.01)/(uNL+.02),1);}`,
markF: m => HEAD + GOUT + `flat in vec4 vR;flat in vec3 vC;flat in vec2 vS;flat in float vA,vZ;in vec2 vL;vec2 px;
${m}
void main(){px=gl_FragCoord.xy;put(medium());}`,

/* two media in one picture, joined where the source says so */
mix: HEAD + `uniform sampler2D a0,a1,a2,b0,b1,b2;uniform int uMask;uniform float uCut;
layout(location=0) out vec4 o0;layout(location=1) out vec4 o1;layout(location=2) out vec4 o2;
void main(){vec2 p=gl_FragCoord.xy;ivec2 q=ivec2(p);vec3 c=src(p,10.);float m=lum(c);
 if(uMask==1)m=(c.r-c.b)*1.2+.5;if(uMask==2)m=detail(p);if(uMask==3)m=(max(c.r,max(c.g,c.b))-min(c.r,min(c.g,c.b)))*1.3;
 if(uMask==4)m=p.x/uR.x;
 bool A=m+(vn(p*.05)-.5)*.05>uCut;
 if(A){o0=texelFetch(a0,q,0);o1=texelFetch(a1,q,0);o2=texelFetch(a2,q,0);}
 else{o0=texelFetch(b0,q,0);o1=texelFetch(b1,q,0);o2=texelFetch(b2,q,0);}}`,

light: HEAD + `uniform sampler2D g0,g1,g2;uniform vec3 uL;uniform float uRel,uShadow;out vec4 o;
float H(vec2 p){return texture(g1,p/uR).x*uRel;}
vec3 hue(vec3 c,float a){float s=sin(a),k=cos(a);vec3 n=vec3(.57735);return c*k+cross(n,c)*s+n*dot(n,c)*(1.-k);}
float room(vec3 d){ // two softboxes and a pale ceiling, what glass and metal see
 float a=smoothstep(.34,.2,abs(d.x+.42))*smoothstep(.4,.26,abs(d.y-.42));
 float b=smoothstep(.1,.05,abs(d.x-.5))*smoothstep(.6,.45,abs(d.y+.1));return a*1.5+b*.7+smoothstep(-.6,1.,d.y)*.12;}
void main(){vec2 p=gl_FragCoord.xy;vec4 A=texelFetch(g0,ivec2(p),0),B=texelFetch(g1,ivec2(p),0),C=texelFetch(g2,ivec2(p),0);
 float h=B.x*uRel;vec2 d=vec2(H(p+vec2(1,0))-H(p-vec2(1,0)),H(p+vec2(0,1))-H(p-vec2(0,1)))*.5;
 d*=1./(1.+length(d)*.18);vec3 N=normalize(vec3(-d,1)),V=vec3(0,0,1);
 vec3 Lv=uL-vec3(p,0);vec3 L=normalize(Lv);vec3 Lh=normalize(uL-vec3(uR*.5,0));
 float jit=fract(52.9829*fract(dot(p,vec2(.06711,.00584))));
 float sh=0.,sc=uR.x/1400.;vec2 dir=normalize(L.xy+1e-5);float tn=L.z/max(length(L.xy),.02);
 for(int i=0;i<14;i++){float t=(float(i)+.4+jit*.9)*(1.1+float(i)*.16)*sc;sh=max(sh,(H(p+dir*t)-h-t*tn)/(1.2*sc+t*.18));}
 sh=1.-clamp(sh,0.,1.)*uShadow;
 float ao=0.;for(int i=0;i<12;i++){float a=(float(i)+jit)*2.4,t=(2.+float(i)*1.35)*sc;ao+=clamp((H(p+vec2(cos(a),sin(a))*t)-h)/t,0.,1.6);}
 ao=1./(1.+ao*.16)*C.w;
 vec3 al=pow(max(A.rgb,0.),vec3(2.2));float gl=A.a,mt=C.x,ss=C.y,ir=C.z;
 float nl=dot(N,L),w=ss*.5;nl=max((nl+w)/(1.+w),0.);
 float flat_=max(L.z,.25);
 vec3 key=vec3(1.05,1.,.93),amb=vec3(.93,.98,1.08);
 float dif=nl/flat_*mix(sh,1.,ss*.35);
 vec3 c=al*(key*dif*.7+amb*ao*.34)*(1.-mt*.75);
 vec3 Hv=normalize(L+V);float nh=max(dot(N,Hv),0.),pw=mix(6.,420.,gl*gl);
 float sp=pow(nh,pw)*(pw+8.)*.02*gl;
 vec3 T=normalize(vec3(B.yz,dot(B.yz,d)));float th=dot(T,Hv),ks=pow(max(1.-th*th,0.),mix(8.,60.,gl));
 float kd=sqrt(max(1.-pow(dot(T,L),2.),0.));
 c=mix(c,al*(key*(kd*.62+.18)*sh+amb*ao*.3)*1.05,B.w*.75);sp=mix(sp,ks*gl*.42,B.w);
 vec3 R=reflect(-V,N);float env=room(R)*gl*gl,fr=.05+.95*pow(1.-max(N.z,0.),5.);
 vec3 f0=mix(vec3(.5),al*1.6+.05,max(mt,B.w*.45));
 c+=f0*sp*sh*key+mix(vec3(env*(fr+.1)),al*(room(R)*1.6+.25)*ao,mt);
 if(ir>0.){float g=dot(T,Hv)*3.+N.x*2.2-N.y*1.7;vec3 k=max(hue(al,sin(g)*1.5),0.)*(.5+1.3*ks)*sh;c=mix(c,k*(key*dif*.7+.3*ao),ir*.55*smoothstep(-.4,1.,cos(g*1.3)));}
 o=vec4(max(c,0.),1);}`,
show: HEAD + `uniform sampler2D tLit,tLin;uniform float uLock,uSplit;uniform vec2 uOut;out vec4 o;
vec3 lo(sampler2D t,vec2 u){float L=log2(max(uR.x,uR.y)/42.);vec2 k=exp2(L)/uR*.5;vec3 c=vec3(0);
 for(int j=-1;j<=1;j++)for(int i=-1;i<=1;i++)c+=textureLod(t,u+vec2(i,j)*k,L).rgb*(i==0?2.:1.)*(j==0?2.:1.);return c/16.;}
void main(){vec2 u=gl_FragCoord.xy/uOut;vec3 c=texture(tLit,u).rgb;
 vec3 a=lo(tLit,u)+.004,b=lo(tLin,u)+.004;c*=mix(vec3(1),clamp(b/a,.45,2.6),uLock);
 c=mix(c,1.-exp(-c*1.35),smoothstep(.72,1.5,max(c.r,max(c.g,c.b))));
 c=pow(max(c,0.),vec3(1./2.2));if(u.x<uSplit)c=textureLod(tSrc,u,0.).rgb;
 if(uSplit>0.&&abs(u.x-uSplit)*uOut.x<1.)c=vec3(1);
 o=vec4(c+(hp(gl_FragCoord.xy).x-.5)/255.,1);}`,
};

class Handmade {
  constructor(canvas, media) {
    const gl = this.gl = canvas.getContext('webgl2', { antialias: false, alpha: false, preserveDrawingBuffer: true, powerPreference: 'high-performance' });
    if (!gl) throw Error('This browser has no WebGL2.');
    if (!gl.getExtension('EXT_color_buffer_float')) throw Error('This GPU cannot render to float textures.');
    this.fblend = !!gl.getExtension('EXT_float_blend');
    this.canvas = canvas; this.media = media; this.progs = {}; this.tick = 0;
    gl.bindVertexArray(gl.createVertexArray()); gl.pixelStorei(gl.UNPACK_FLIP_Y_WEBGL, true);
    this.src = gl.createTexture(); this.layers = [{}, {}];
  }
  // ---- plumbing
  prog(key, vs, fs) {
    if (this.progs[key]) return this.progs[key];
    const gl = this.gl, p = gl.createProgram();
    for (const [t, s] of [[gl.VERTEX_SHADER, vs], [gl.FRAGMENT_SHADER, fs]]) {
      const o = gl.createShader(t); gl.shaderSource(o, s); gl.compileShader(o);
      if (!gl.getShaderParameter(o, gl.COMPILE_STATUS)) throw Error(key + ': ' + gl.getShaderInfoLog(o));
      gl.attachShader(p, o);
    }
    gl.linkProgram(p);
    if (!gl.getProgramParameter(p, gl.LINK_STATUS)) throw Error(key + ' link: ' + gl.getProgramInfoLog(p));
    const u = {}; for (let i = 0, n = gl.getProgramParameter(p, gl.ACTIVE_UNIFORMS); i < n; i++) {
      const a = gl.getActiveUniform(p, i); u[a.name] = { l: gl.getUniformLocation(p, a.name), t: a.type };
    }
    return this.progs[key] = { p, u };
  }
  use(pr, vals) {
    const gl = this.gl; gl.useProgram(pr.p); let unit = 0;
    const all = { uR: [this.W, this.H], tSrc: this.src, tFlow: this.flow && this.flow.tex[0], uTick: this.tick, ...vals };
    for (const k in pr.u) {
      const v = all[k], { l, t } = pr.u[k]; if (v === undefined) continue;
      if (t === gl.SAMPLER_2D) { gl.activeTexture(gl.TEXTURE0 + unit); gl.bindTexture(gl.TEXTURE_2D, v); gl.uniform1i(l, unit++); }
      else if (t === gl.FLOAT) gl.uniform1f(l, v); else if (t === gl.INT) gl.uniform1i(l, v);
      else if (t === gl.FLOAT_VEC2) gl.uniform2f(l, v[0], v[1]); else gl.uniform3f(l, v[0], v[1], v[2]);
    }
  }
  target(w, h, fmts, depth) {
    const gl = this.gl, fb = gl.createFramebuffer(), tex = []; gl.bindFramebuffer(gl.FRAMEBUFFER, fb);
    fmts.forEach((f, i) => {
      const t = gl.createTexture(), near = f === 'RGBA32F' || f === 'RG32F'; gl.bindTexture(gl.TEXTURE_2D, t);
      gl.texStorage2D(gl.TEXTURE_2D, f === 'MIP' ? Math.floor(Math.log2(Math.max(w, h))) + 1 : 1, gl[f === 'MIP' ? 'RGBA16F' : f], w, h);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, near ? gl.NEAREST : f === 'MIP' ? gl.LINEAR_MIPMAP_LINEAR : gl.LINEAR);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, near ? gl.NEAREST : gl.LINEAR);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE); gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
      gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0 + i, gl.TEXTURE_2D, t, 0); tex.push(t);
    });
    gl.drawBuffers(fmts.map((_, i) => gl.COLOR_ATTACHMENT0 + i));
    let rb; if (depth) { rb = gl.createRenderbuffer(); gl.bindRenderbuffer(gl.RENDERBUFFER, rb); gl.renderbufferStorage(gl.RENDERBUFFER, gl.DEPTH_COMPONENT24, w, h); gl.framebufferRenderbuffer(gl.FRAMEBUFFER, gl.DEPTH_ATTACHMENT, gl.RENDERBUFFER, rb); }
    return { fb, tex, w, h, rb };
  }
  free(t) { if (!t) return; const gl = this.gl; gl.deleteFramebuffer(t.fb); t.tex.forEach(x => gl.deleteTexture(x)); if (t.rb) gl.deleteRenderbuffer(t.rb); }
  to(t) { const gl = this.gl; gl.bindFramebuffer(gl.FRAMEBUFFER, t ? t.fb : null); gl.viewport(0, 0, t ? t.w : this.canvas.width, t ? t.h : this.canvas.height); }
  full(key, t, vals, fs) { this.to(t); this.use(this.prog(key, FS, fs || P[key]), vals); this.gl.drawArrays(this.gl.TRIANGLES, 0, 3); }

  // ---- source
  resize(sw, sh, long) {
    const k = long / Math.max(sw, sh), W = Math.round(sw * k), H = Math.round(sh * k);
    if (W === this.W && H === this.H) return; this.W = W; this.H = H; this.canvas.width = W; this.canvas.height = H;
    const G = ['RGBA16F', 'RGBA16F', 'RGBA8'], ak = 480 / Math.max(W, H), aw = Math.round(W * ak), ah = Math.round(H * ak);
    ['T0', 'T1', 'T2', 'flow', 'lit', 'lin', 'mixG'].forEach(n => this.free(this[n])); this.mixG = null;
    this.T0 = this.target(aw, ah, ['RGBA16F']); this.T1 = this.target(aw, ah, ['RGBA16F']); this.T2 = this.target(aw, ah, ['RGBA16F']);
    this.flow = this.target(aw, ah, ['RGBA16F']); this.lit = this.target(W, H, ['MIP']); this.lin = this.target(W, H, ['MIP']); this.ak = 1 / ak;
    this.layers = this.layers.map(L => { ['G', 'id', 'id2', 'low', 'A', 'B', 's0', 's1', 'sum'].forEach(n => this.free(L[n])); return {}; }); this.Gf = G;
  }
  upload(el) { // image, canvas or video
    const gl = this.gl; gl.activeTexture(gl.TEXTURE0); gl.bindTexture(gl.TEXTURE_2D, this.src);
    gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA8, gl.RGBA, gl.UNSIGNED_BYTE, el); gl.generateMipmap(gl.TEXTURE_2D);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.LINEAR_MIPMAP_LINEAR);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE); gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
    this.full('tensor', this.T0, { uU: this.ak });
    const bl = (a, b, d) => this.full('blur', b, { tA: a.tex[0], uD: d });
    bl(this.T0, this.T1, [.7, 0]); bl(this.T1, this.T0, [0, .7]);
    bl(this.T0, this.T1, [4, 0]); bl(this.T1, this.T2, [0, 4]);
    this.full('flow', this.flow, { tA: this.T0.tex[0], tB: this.T2.tex[0] });
    this.full('linear', this.lin, {}); gl.bindTexture(gl.TEXTURE_2D, this.lin.tex[0]); gl.generateMipmap(gl.TEXTURE_2D);
  }

  // ---- laying marks
  common(m, o) { const u = m.unit * o.size * Math.max(this.W, this.H) / 1400; return { uU: u, uDet: o.detail, uFlow: o.flow, uK: o.knob, uBoil: o.boil }; }
  lay(i, m, o, fresh) {
    const L = this.layers[i], gl = this.gl, c = this.common(m, o); L.G = L.G || this.target(this.W, this.H, this.Gf, true);
    if (m.kind === 'cell') this.layCells(L, m, c, fresh); else {
      gl.disable(gl.DEPTH_TEST); this.full('f_' + m.id, L.G, c, P.field(m.back));
      if (m.kind === 'mark') this.layMarks(L, m, c);
    }
    return L.G;
  }
  layMarks(L, m, c) {
    const gl = this.gl; this.to(L.G); gl.enable(gl.DEPTH_TEST); gl.depthFunc(gl.LESS); gl.clearDepth(1); gl.clear(gl.DEPTH_BUFFER_BIT);
    const pr = this.prog('m_' + m.id, P.markV(m.place), P.markF(m.frag)), seg = m.seg || 1;
    m.layers.forEach((y, i) => {
      const area = (c.uU * y.m) ** 2 * m.area * (m.areaK ? m.areaK(c.uK) : 1), n = Math.min(220000, this.W * this.H / area * y.cov);
      const gx = Math.max(1, Math.round(Math.sqrt(n * this.W / this.H))), gy = Math.max(1, Math.round(n / gx));
      this.use(pr, { ...c, uGrid: [gx, gy], uLay: i, uNL: m.layers.length, uM: y.m, uSeg: seg });
      gl.drawArraysInstanced(gl.TRIANGLE_STRIP, 0, 2 * (seg + 1), gx * gy);
    });
    gl.disable(gl.DEPTH_TEST);
  }
  seed(L, c) { // more, smaller sites where the picture is busy
    const gl = this.gl, { w, h } = this.flow, f = new Float32Array(w * h * 4); this.to(this.flow); gl.readPixels(0, 0, w, h, gl.RGBA, gl.FLOAT, f);
    const cdf = new Float32Array(w * h); let t = 0; const px = this.ak * this.ak;
    for (let i = 0; i < w * h; i++) { const d = f[i * 4 + 3], s = 1 + (1.45 + (.5 - 1.45) * d - 1) * c.uDet; t += px / (c.uU * c.uU * s * s); cdf[i] = t; }
    const n = L.n = Math.max(8, Math.min(MAXN, Math.round(t))), a = new Float32Array(MAXN * 4); let j = 0, x = 7;
    const rnd = () => (x = (x * 48271) % 2147483647) / 2147483647;
    for (let k = 0; k < n; k++) { const v = (k + rnd()) / n * t; while (j < w * h - 1 && cdf[j] < v) j++; a[k * 4] = (j % w + rnd()) * this.ak; a[k * 4 + 1] = ((j / w | 0) + rnd()) * this.ak; const d = f[j * 4 + 3]; a[k * 4 + 2] = 1 + (1.45 - .95 * d - 1) * c.uDet; }
    gl.bindTexture(gl.TEXTURE_2D, L.s0.tex[0]); gl.pixelStorei(gl.UNPACK_FLIP_Y_WEBGL, false);
    gl.texSubImage2D(gl.TEXTURE_2D, 0, 0, 0, SW, SH, gl.RGBA, gl.FLOAT, a); gl.pixelStorei(gl.UNPACK_FLIP_Y_WEBGL, true);
    this.to(L.sum); gl.clearBufferfv(gl.COLOR, 0, [0, 0, 0, 0]); gl.clearBufferfv(gl.COLOR, 1, [0, 0, 0, 0]);
  }
  voronoi(L, m, c, t, sc, jit) {
    const gl = this.gl; this.to(t); gl.clearBufferfv(gl.COLOR, 0, [-1, 0, 0, 9]); gl.enable(gl.DEPTH_TEST); gl.depthFunc(gl.LESS); gl.clearDepth(1); gl.clear(gl.DEPTH_BUFFER_BIT);
    this.use(this.prog('vor', P.vorV, P.vorF), { ...c, tSite: L.s0.tex[0], tCol: L.sum.tex[1], uReach: m.reach || 2, uSc: sc, uJit: jit, uMet: m.met || 0, uAsp: m.asp || 1, uCW: m.cw || 0 });
    gl.drawArraysInstanced(gl.TRIANGLE_STRIP, 0, 4, L.n); gl.disable(gl.DEPTH_TEST);
  }
  lloyd(L, m, c, relax) {
    const gl = this.gl, l = L.low; this.voronoi(L, m, c, l, L.sc, 0);
    this.to(L.sum); gl.clearBufferfv(gl.COLOR, 0, [0, 0, 0, 0]); gl.clearBufferfv(gl.COLOR, 1, [0, 0, 0, 0]);
    gl.enable(gl.BLEND); gl.blendFunc(gl.ONE, gl.ONE); this.use(this.prog('acc', P.accV, P.accF), { ...c, tId: l.tex[0], tSite: L.s0.tex[0], uSc: L.sc });
    gl.drawArrays(gl.POINTS, 0, l.w * l.h); gl.disable(gl.BLEND);
    if (relax) { this.full('upd', L.s1, { ...c, tSite: L.s0.tex[0], tSum: L.sum.tex[0], uRelax: relax }); [L.s0, L.s1] = [L.s1, L.s0]; }
  }
  layCells(L, m, c, fresh) {
    const gl = this.gl, { W, H } = this, sc = Math.max(1, c.uU / 14);
    if (!L.s0) { L.s0 = this.target(SW, SH, ['RGBA32F']); L.s1 = this.target(SW, SH, ['RGBA32F']); const f = this.fblend ? 'RGBA32F' : 'RGBA16F'; L.sum = this.target(SW, SH, [f, f]); L.id = this.target(W, H, ['RGBA32F'], true); L.id2 = this.target(W, H, ['RGBA32F'], true); L.A = this.target(W, H, ['RG32F']); L.B = this.target(W, H, ['RG32F']); }
    if (L.sc !== sc) { this.free(L.low); L.low = this.target(Math.round(W / sc), Math.round(H / sc), ['RGBA32F'], true); L.sc = sc; fresh = true; }
    if (fresh || !L.n) { this.seed(L, c); for (let i = 0; i < 14; i++) this.lloyd(L, m, c, 1); }
    else this.lloyd(L, m, c, .5);
    this.lloyd(L, m, c, 0); this.voronoi(L, m, c, L.id, 1, c.uBoil);
    if (m.cw) for (let i = 0; i < 2; i++) { this.full('maj', L.id2, { ...c, tId: L.id.tex[0], tSite: L.s0.tex[0], uRad: Math.max(2.5, c.uU * .11) }); [L.id, L.id2] = [L.id2, L.id]; }
    this.full('jf0', L.A, { tId: L.id.tex[0], tCol: L.sum.tex[1], uMerge: m.merge || 0 });
    for (let s = 1 << Math.ceil(Math.log2(c.uU * .8)); s >= 1; s >>= 1) { this.full('jf', L.B, { tA: L.A.tex[0], uStep: s }); [L.A, L.B] = [L.B, L.A]; }
    this.full('c_' + m.id, L.G, { ...c, tId: L.id.tex[0], tJf: L.A.tex[0], tSite: L.s0.tex[0], tCol: L.sum.tex[1] }, P.cell(m.frag));
  }
  // ---- one picture. o: {a:{id,size,...}, b:null|{...}, mask, cut, relief, lock, light:[x,y,z], split}
  build(o, fresh) {
    const get = k => this.media.find(m => m.id === k), a = this.lay(0, get(o.a.id), o.a, fresh);
    this.G = a; if (!o.b) return; const b = this.lay(1, get(o.b.id), o.b, fresh);
    this.mixG = this.mixG || this.target(this.W, this.H, this.Gf);
    this.full('mix', this.mixG, { a0: a.tex[0], a1: a.tex[1], a2: a.tex[2], b0: b.tex[0], b1: b.tex[1], b2: b.tex[2], uMask: o.mask, uCut: o.cut }); this.G = this.mixG;
  }
  light(o) {
    const gl = this.gl, m = Math.max(this.W, this.H), l = o.light, g = this.G.tex;
    this.full('light', this.lit, { g0: g[0], g1: g[1], g2: g[2], uL: [l[0] * this.W, l[1] * this.H, l[2] * m], uRel: o.relief, uShadow: .8 });
    gl.activeTexture(gl.TEXTURE0); gl.bindTexture(gl.TEXTURE_2D, this.lit.tex[0]); gl.generateMipmap(gl.TEXTURE_2D);
    this.full('show', null, { tLit: this.lit.tex[0], tLin: this.lin.tex[0], uLock: o.lock, uSplit: o.split || 0, uOut: [this.canvas.width, this.canvas.height] });
  }
}
window.Handmade = Handmade;
~~~~

</details>

## Appendix C: render test script

Node with Playwright. Renders paints headless and saves PNGs. Expects the source in a `handmade` folder beside it. Example: `node shot.js /photo.png impasto,knife 1400 out`, or `all` for every paint. `a+b` mixes two.

<details>
<summary><code>shot.js</code></summary>

~~~~js
const {chromium}=require('playwright');const http=require('http'),fs=require('fs'),path=require('path');
const [,,img,ids,long='1400',out='out']=process.argv,over=process.env.OVER||'{}';const root=__dirname;
(async()=>{const s=http.createServer((q,r)=>{const f=path.join(root,decodeURI(q.url.split('?')[0]));if(!fs.existsSync(f)||fs.statSync(f).isDirectory()){r.writeHead(200,{'content-type':'text/html'});return r.end('<canvas id=c></canvas><script src=/handmade/engine.js></script><script src=/handmade/media.js></script>')}r.end(fs.readFileSync(f))}).listen(0);
const b=await chromium.launch({args:['--use-gl=angle','--use-angle=swiftshader','--enable-unsafe-swiftshader','--ignore-gpu-blocklist']});const p=await b.newPage();p.on('console',m=>console.log(m.text()));p.on('pageerror',e=>console.log('ERR',e.message));
await p.goto('http://localhost:'+s.address().port+'/');fs.mkdirSync(path.join(root,out),{recursive:true});
const all=await p.evaluate(()=>MEDIA.map(m=>m.id));
for(const id of ids==='all'?all:ids.split(',')){const t=Date.now();const r=await p.evaluate(async([img,id,long,over])=>{try{window.im=window.im||await new Promise(r=>{const i=new Image;i.onload=()=>r(i);i.src=img});
 if(!window.H){H=new Painter(document.getElementById('c'),MEDIA);H.resize(im.width,im.height,long);H.upload(im)}
 const mk=(id)=>{const m=MEDIA.find(m=>m.id===id);return{id,size:1,detail:m.detail,flow:1,knob:m.knob[1],boil:0,...over}};const [a,b2]=id.split('+');const m=MEDIA.find(m=>m.id===a);
 const o={a:mk(a),b:b2?mk(b2):null,mask:over.mask||0,cut:over.cut||.45,relief:m.relief,lock:m.lock,wet:m.wet,back:m.back_light,light:over.light||[-.25,1.3,.55]};H.build(o,true);H.light(o);const e=H.gl.getError();return [e,document.getElementById('c').toDataURL('image/png')]}catch(e){return [e.message]}},[img,id,+long,JSON.parse(over)]);
 if(!r[1]){console.log(id,'FAIL',r[0]);continue}console.log(id,'gl',r[0],Date.now()-t+'ms');fs.writeFileSync(path.join(root,out,id+'.png'),Buffer.from(r[1].split(',')[1],'base64'))}
await b.close();s.close()})();
~~~~

</details>
