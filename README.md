<p align="center">
  <img src="assets/icon/paintify.png" width="96" alt="">
</p>

<h1 align="center">Paintify</h1>

<p align="center">
  <b>Turn your photos and videos into paintings.</b><br>
  Painted brushstrokes, designed for motion.
</p>

<p align="center">
  <a href="#download"><b>Install on Mac</b></a>
  &nbsp;·&nbsp;
  <a href="https://github.com/BrownBearr/paintify-GPU/releases/latest"><b>Download for Windows</b></a>
</p>

<p align="center">
  <img src="docs/media/hero-coffee.jpg" width="820" alt="A photo of an espresso cup on the left, the same photo painted in thick swirling oil strokes on the right">
</p>

## Painted, stroke by stroke

Paintify studies your picture, decides where a stroke is needed, follows the shapes and edges with a brush, and lays paint down stroke by stroke, coarse to fine, the way a painter blocks in a canvas and then works up the detail.

Every result is made of strokes you can control, so the same photo can become a loose wash or a dense, ridged impasto with a few slider moves. The strokes are built for moving pictures as much as stills: they follow the motion in your footage and hold steady where nothing moves. It all runs on your graphics card, so it's fast, private, and gives the same painting every time.

<p align="center">
  <img src="docs/media/pair-rocket.jpg" width="820" alt="A night photo of a rocket on the launch pad, and the same scene painted with swirling strokes in the sky">
</p>

## Video too

Drop in a clip and Paintify paints every frame. Watch it play back painted in real time, then export the finished video.

<p align="center">
  <img src="docs/media/video-cat.webp" width="480" alt="A slow push-in on a cat's face, painted frame by frame in heavy oil strokes">
</p>

## Pick a brush

Choose from more than twenty brushes inspired by the history of painting: Van Gogh's rhythmic ridges, Monet's broken colour, Seurat's dots, Cézanne's flat hatching, a palette knife, watercolour, ukiyo-e, sumi-e and more. A brush changes the shape and texture of every mark, while the colours stay true to your image. Changing brushes also preserves the stroke paths, colour, ground, and finish settings in a loaded look.

<p align="center">
  <img src="docs/media/brushes-cat.jpg" width="820" alt="The same photo of a cat painted with four different brushes">
</p>

## Or paint it wet

Switch the renderer to **Wet paint** for twelve physical paints: impasto, swirling oil, palette knife, dry brush, wet into wet, gouache, divided dabs, egg tempera, paint on glass, ink wash, flung enamel and cracked glaze. Every mark has thickness and catches one light, and the colours stay your image's. See [Wet paint](docs/wet_paint.md).

## How it works

1. **Download** Paintify for Mac or Windows and open it.
2. **Import** an image, a video, or a whole folder of images. Drag and drop works too.
3. **Shape the look.** Pick a brush, then adjust stroke size, length, curvature, paint thickness and lighting until it looks right. A split view shows the original and the painting side by side as you work.
4. **Export** a PNG, a batch of paintings, or a painted video.

<p align="center">
  <img src="docs/media/app.jpg" width="900" alt="The Paintify window: a split view of the original and painted espresso cup, with brush and stroke controls on the right">
</p>

<p align="center">
  <img src="docs/media/pair-coffee.jpg" width="820" alt="The espresso cup photo and a softer, broken-colour painting of it">
</p>

## What you get

- **Live preview.** Every change repaints in a moment, right on your graphics card.
- **Your colours, your composition.** Paintify adds the brushwork and leaves the picture yours.
- **Paint you can see.** Raised paint catches the light, with adjustable thickness and light direction.
- **Steady video.** Strokes stay put where nothing moves, so footage doesn't flicker.
- **Save your looks.** Store a set of brush and stroke settings and reuse it on any image.
- **Batch mode.** Paint a whole folder in one go.
- **Made for each platform.** A real Mac app on Apple silicon and Intel with a native menu bar, trackpad pinch and Retina display, and a native Windows app.

## Download

| | |
|---|---|
| **Mac** (macOS 12 or later) | One line in Terminal, below. Apple silicon and Intel. |
| **Windows** (10 or 11, 64-bit) | [Windows ZIP](https://github.com/BrownBearr/paintify-GPU/releases/latest) |

**Mac:** open **Terminal** (press ⌘ Space and type Terminal), paste this line and press Return:

```
curl -fsSL https://raw.githubusercontent.com/BrownBearr/paintify-GPU/main/install.sh | bash
```

Paintify installs into Applications and opens straight away. Run the same line again any time to update. (Prefer a DMG? It's on the [releases page](https://github.com/BrownBearr/paintify-GPU/releases/latest), but macOS will block it on first launch until the app is registered with Apple.)

**Windows:** unzip the folder anywhere and double-click `run.bat`. If Windows SmartScreen appears, choose **More info > Run anyway**.

**Video** import and export also need ffmpeg, a free video tool: on a Mac run `brew install ffmpeg`, on Windows [download it](https://ffmpeg.org/download.html) and add it to your PATH. Still images work without it.

---

<sub>Built on Hertzmann's painterly rendering, ported from <a href="https://github.com/BrownBearr/PainterlyImageCreatorWeb">PainterlyImageCreatorWeb</a> to the GPU. Developers: see <a href="docs/BUILDING.md">building from source and the command line</a>. Example photos: Chelsea the cat (Stefan van der Walt) and espresso cup (Rachel Michetti), both CC0; Falcon 9 launch (SpaceX), public domain.</sub>
