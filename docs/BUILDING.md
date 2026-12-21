# Building and running Paintify

This is the developer guide: building from source, the command line, and how the renderer is organised. For what the app does, see the [README](../README.md).

A GPU painting editor for images and video, for Windows and macOS. The editor combines a Hertzmann stroke renderer with editable, era-inspired **brush textures**. Choosing an era changes the shape and surface of the mark: tip, bristles, load, dryout, edges, and raised paint. It does not apply that era's palette, composition, ground, or finishing effects.

## Start

Run tools\build.bat, then double-click run.bat. Drag an image or video onto run.bat to open it directly. The initial synthetic image is a demo; load a file to enable export.

To launch it like any installed app, run tools\install.bat. It builds Paintify, installs it to %LOCALAPPDATA%\Programs\Paintify (no admin rights), and adds a Start menu shortcut, so it opens from Start or by typing "Paintify" in Windows search. Run it again after pulling changes to update; tools\install.bat -Uninstall removes it. The shortcut starts in Pictures\Paintify, so the default export folder is created there.

The inspector has two tabs. **Look** holds the sections Brush, Strokes, Colour, Ground & finish and (for video) Video motion; **Export** holds the output settings. **Stroke size** changes only the coarse-to-fine brush radii (the numbers are radii, so a stroke is about twice as wide). **Save look...** and **Open look...** store the complete editable settings in an .sbr file. Old .sbr files keep their saved full-look settings; choosing a new brush clears their legacy artistic effects and per-layer overrides, while radius and core path controls stay editable. Unknown keys from a newer version are skipped with a warning, not rejected.

**Spacing** sets the candidate cell pitch to about radius × spacing, so higher values give fewer strokes. Min and max length, curvature and the image direction field govern how each stroke is traced. **Steady strokes** (Video motion) reuses paint where nothing moved and turns on motion tracking; Play turns it on automatically, and switching it off also disables coherence for video export.

## macOS

Paintify runs natively on macOS 12 or later, on Apple silicon and Intel Macs. macOS has no OpenGL compute shaders, so on the Mac the renderer runs on Metal: the same `pipeline.cpp` drives a small GL-on-Metal layer (`src/mac/gl_metal.mm`), and the same GLSL shaders are translated to Metal Shading Language at load time with glslang and SPIRV-Cross. Cmd+R reloads edited shaders exactly as F5 does on Windows.

Build it with the Xcode command line tools, CMake and vcpkg:

    xcode-select --install
    brew install cmake ninja
    git clone https://github.com/microsoft/vcpkg ~/vcpkg && ~/vcpkg/bootstrap-vcpkg.sh
    tools/build_mac.sh              # build/Paintify.app
    tools/build_mac.sh --install    # also copies it to /Applications
    tools/build_mac.sh --dmg        # also writes dist/Paintify-<version>-macOS-<arch>.dmg

It behaves like a Mac app: a full menu bar (⌘O open, ⇧⌘O open look, ⌘S save look, ⌘E export, ⌘1/2/3 views, ⌘0 actual size, ⌘9 fit, ⌘R reload shaders, ⌃⌘F full screen), Open Recent, system open and save panels, Open With from Finder and drops on the Dock icon (images, videos, folders and `.sbr` looks), the file's proxy icon in the title bar and the unsaved dot while a look has changes, pinch to zoom and two-finger scroll to pan, Retina-sharp text, and no redrawing while nothing changes. Launched from Finder it works in ~/Pictures/Paintify.

Video needs ffmpeg (`brew install ffmpeg`); the app finds Homebrew's copy even when launched from Finder. The app is ad-hoc signed, not notarized: the first time, right-click it and choose Open (or allow it under System Settings > Privacy & Security).

The command line is the executable inside the bundle:

    build/Paintify.app/Contents/MacOS/Paintify --headless --in assets/sample.jpg --style cezanne --out painted.png

Command-line jobs (`--headless`, `--video`, `--batch`, `--frames`) open no window on macOS.

## Portable release

On Windows this app requires an OpenGL 4.6 GPU. Build with MSVC Build Tools, CMake 3.21 or newer, Ninja, and vcpkg; dependencies are in vcpkg.json. tools\build.bat locates Visual Studio and accepts VCPKG_ROOT if vcpkg is elsewhere.

    tools\build.bat
    cmake --install build --prefix dist\Paintify
    cpack --config build\CPackConfig.cmake -B dist

The ZIP contains paintify.exe, its runtime DLLs, shaders, fonts, licence notices, run.bat and the project README. Shader loading prefers the folder beside the executable, so the release can run outside the source checkout. Video import/export also requires ffmpeg and ffprobe on PATH; image editing does not.

## Command line

    build\paintify.exe --list-styles
    build\paintify.exe --headless --in assets\sample.jpg --style cezanne --out painted.png
    build\paintify.exe --in photo.jpg --preset Fine
    build\paintify.exe --video clip.mp4 --out painted.mp4 --style vangogh --temporal-diff 12 --flow 4
    build\paintify.exe --batch photos --outdir painted --format png

--style chooses a brush texture. --preset chooses a radius set; legacy names such as impressionist remain accepted. --style-scale is an optional procedural brush width multiplier. --help lists the rest of the painting, video, and export flags.

Output format follows the extension: `--out x.jpg` writes a JPEG, and a video `--out` of .mp4, .mov, .mkv, .webm or .gif picks a matching encoder (H.264, VP9 for WebM, a palette GIF). Phone photos are turned upright from their EXIF orientation, and images larger than 8192 px or 24 MP are scaled down on load.

Set `PAINTIFY_GL_DEBUG=1` to get OpenGL debug output in a release build; debug builds always have it.

## Known limitations

- Windows CI builds the app but cannot render (no GPU on the runner); macOS CI renders every brush.
- Video input needs ffmpeg and ffprobe on PATH; still images do not.
- HDR video is tone-mapped by ffmpeg's default conversion, so it looks flat. Paintify warns when it opens one.
- Transparent images are laid on white; output images and video have no alpha.
- Photos over 24 MP (or 8192 px on a side) are scaled down on load: the renderer holds about 120 bytes of GPU memory per pixel.
- Era looks: `--style` applies a brush's marks only, not the palette, ground or finish of that era (see above).

The renderer was ported from [PainterlyImageCreatorWeb](https://github.com/BrownBearr/PainterlyImageCreatorWeb). See [the comparison notes](comparison.md) for the original GPU/CPU reference analysis, and [the roadmap](roadmap.md) for what comes next.
