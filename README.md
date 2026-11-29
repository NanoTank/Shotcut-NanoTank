# Shotcut NanoTank

[Deutsch](README.de.md)

Shotcut NanoTank is an unofficial, extended Linux edition of the Shotcut video editor, maintained by NanoTank. It adds tools for timeline editing, footage repair and export. Thanks to the Shotcut and MLT contributors for the editor and media framework on which this project is based. [Official Shotcut](https://shotcut.org/) · [Upstream source](https://github.com/mltframework/shotcut) · [Shotcut credits](https://shotcut.org/credits/)

## NanoTank features

- **Numeric speed ramps.** Set forward speed and keyframes numerically. Source-time ramps can adjust the clip duration to match the ramp. [Speed ramp notes](STATUS.md#quellzeitbasierte-speedramp-mit-automatischer-clipverkürzung)
- **RIFE interpolation.** Use an external RIFE executable and model to generate slow-motion footage. The timeline tool can apply a ramp to the result with braking and acceleration phases and optional audio pitch correction. [RIFE workflow](extensions/docs/RIFE-PHASE-3.md)
- **Transitions and camera flash.** Use SpeedZoom with motion blur and an optional frame-based crossfade, or fade through a chosen color. Camera flashes can follow a clip position or use an absolute timeline position. They are silent by default and can synchronize a local PCM WAV file to the flash. [SpeedZoom crossfade](extensions/docs/SPEEDZOOM-BLEND.md) · [Color fade](extensions/docs/FADE-THROUGH-WHITE.md) · [Camera flash](extensions/docs/CAMERA-FLASH.md)
- **ScrollText.** Create scrolling titles and credits with rich text, HTML import, motion settings and optional shadows. [ScrollText](extensions/docs/SCROLLTEXT-PHASE-1C.md)
- **Timeline markers and chapters.** Bind markers to source frames, import embedded chapters as editable timeline markers and include active chapters in supported exports. [Markers and chapters](extensions/docs/CHAPTER-MARKERS.md)
- **Multi-audio import and export.** Import source audio streams as separate timeline tracks. Configure individual outputs, mixes, names, languages and disposition flags where supported. Tracks can use Shotcut filters such as RNNoise before encoding. [Import](extensions/docs/MULTI-AUDIO-IMPORT.md) · [Export](extensions/docs/MULTI-AUDIO-EXPORT.md)
- **Stream copy and codec search.** Copy eligible video or audio streams without re-encoding, combine copied and encoded outputs, and search the video and audio encoder lists by name or family. [Stream copy](extensions/docs/STREAM-COPY-EXPORT.md)
- **NanoTank Cleanup.** Diagnose source footage, inspect original frames, correct aspect ratio and preview frame repairs. Supported repairs can produce a separate rendered file and can be adopted in the timeline in eligible cases. The `feature/adaptive-frame-repair` development branch also implements adaptive cadence detection. [Cleanup](extensions/docs/CLEANUP-PHASE-2C.md)

## Install on Linux

The tested package format is an x86_64 Linux AppImage. When a release is available, download its AppImage and matching `.AppImage.sha256` file from the project's Releases page. In the download directory, set `image` to the exact downloaded filename.

```bash
image='REPLACE_WITH_THE_DOWNLOADED_FILENAME.AppImage'
sha256sum -c "$image.sha256" && chmod +x "$image" && "./$image"
```

If FUSE is unavailable, run `"./$image" --appimage-extract` in a writable directory and start `./squashfs-root/AppRun`. The AppImage uses a separate `shotcut-nanotank` data directory under the XDG data directory. Set `SHOTCUT_NANOTANK_APPDATA` to choose another location.

## Build from source

Use a Linux x86_64 checkout with Docker, Python 3 with tar archive extraction filters, and curl. From the repository root, pull the SDK image named in the lockfile and run the build script. It downloads and verifies the pinned runtime and tools, builds the MLT timeremap overlay and application, runs the SDK tests and packages the result.

```bash
sdk_image=$(python3 -c 'import json; print(json.load(open("extensions/build/appimage.lock.json"))["sdk_image"])')
docker pull "$sdk_image"
bash extensions/build/appimage.sh --download
```

The AppImage, checksum and build provenance are written to `out/`. Native development builds and isolated launchers are described in the build guide. [Build and test guide](extensions/README.md) · [SDK and runtime lockfile](extensions/build/appimage.lock.json)

## Known limitations

- NanoTank integrations have been tested on Linux x86_64. Codec and hardware encoding availability depends on the FFmpeg build, device and drivers.
- Stream copy applies to eligible streams with compatible timing and container support. Cuts, mixing, filters, proxies or speed changes can require encoding. Chapter and track metadata support varies by container.
- RIFE requires a separately installed compatible executable and model. Keep space for generated footage. Cleanup timeline adoption is restricted to verified constant-frame-rate cases. Variable-frame-rate workflows retain separate diagnostic and experimental repair paths.
- Keep original media and project files. A custom camera-flash WAV remains an external file referenced by the project.

## License and credits

The Shotcut-derived application is licensed under the GNU General Public License version 3 or later as specified in the applicable source notices. Third-party code and assets retain their own notices and terms. A distributed AppImage requires the applicable notices and corresponding source for the components it contains, including the build and packaging materials required by their licenses. [GPL text](COPYING) · [Upstream credits](https://shotcut.org/credits/)

For fork-specific bug reports, include the version or commit, Linux distribution, and reproducible steps. Use synthetic or licensed examples and remove private paths, credentials and project data before sharing logs. Issues reproducible in official Shotcut can be reported through its support channels. [Official Shotcut support](https://shotcut.org/howtos/)
