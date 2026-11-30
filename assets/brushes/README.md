# Brush images

Every `.png` / `.jpg` here is loaded as a stamp brush (Brush menu: Scanned
strokes / Scanned dabs / Scanned mix, or Mark: "Stamp" with the Scanned
switches on). A `brushes` folder beside `paintify.exe` is used instead when it
exists. See SOURCES.md for where the bundled images come from.

- One brushstroke (or dab, or splat) per image, at any angle.
- Coverage comes from alpha when the image has transparency, otherwise from
  darkness on a white scan. Darker / more opaque reads as thicker paint.
- Subfolders `strokes/`, `dabs/` and `splats/` are separate groups (Brush panel:
  Scanned strokes / dabs / splats). Images directly in this folder join strokes.
- Up to 96 images in all, loaded in file-name order. Each is straightened along
  its main axis and its coverage normalised, so faint scans work.

Only add images you are allowed to redistribute (CC0 or your own), and record
their source and licence in this folder.
