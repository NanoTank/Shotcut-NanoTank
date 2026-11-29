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

## Build a local AppImage

Use x86_64 Linux with Docker Engine (local, rootful daemon accessible to your regular user), Git, curl, Python 3.12+ or a backport with tar extraction filters, and `flock` from util-linux. No host compiler, Qt or MLT SDK is needed. Ubuntu 24.04 and 26.04 provide the build prerequisites. For other distributions, use equivalent packages. The first build needs access to GitHub and Docker Hub.

```bash
git clone https://github.com/NanoTank/Shotcut-NanoTank.git
cd Shotcut-NanoTank
./build.sh
```

The script downloads the pinned official SDK, portable Shotcut runtime and packaging tools, verifies the input hashes, builds the checked-out sources and runs the SDK tests. The executable `out/Shotcut-NanoTank-<commit>-x86_64.AppImage`, its `.AppImage.sha256` and `out/nanotank-build.json` are produced locally. Verify the checksum from inside `out/` with `sha256sum -c <filename>.AppImage.sha256`, then launch the corresponding AppImage. It uses a separate `shotcut-nanotank` application data directory, configurable with `SHOTCUT_NANOTANK_APPDATA`.

After `git pull`, run `./build.sh` again. Checkouts that contain this entry point use the lockfile from that revision. Downloads and extracted inputs in `.local-sdk/`, Docker's SDK image and incremental compilation in `build/` are reused. For a clean compile, remove `build/integration-sdk`, `build/mlt-timeremap` and `.local-sdk/mlt-config` after builds and tests finish. Successful packaging cleans its temporary files automatically. Failed runs can leave diagnostic files in `build/appimage-install.*` or `test-work/packaging/`. Keep `.local-sdk/downloads/` for future builds. `out/` contains your finished files. Adjust parallelism with `SHOTCUT_JOBS` (default six).

Direct AppImage launch requires working FUSE. On Ubuntu 24.04/26.04, install `libfuse2t64` for FUSE 2 userspace support. If FUSE is unavailable, run the AppImage with `--appimage-extract` in a writable directory and run `./squashfs-root/AppRun`. The portable runtime requires the host graphics stack. On minimal Ubuntu installs, install `libva2 libva-drm2 libva-x11-2 libopengl0 libegl1 libgl1 libglx0` if missing. A graphical launch requires a desktop session. [Build and test guide](extensions/README.md) · [SDK and runtime lockfile](extensions/build/appimage.lock.json)

## Known limitations

- NanoTank integrations have been tested on Linux x86_64. Codec and hardware encoding availability depends on the FFmpeg build, device and drivers.
- Stream copy applies to eligible streams with compatible timing and container support. Cuts, mixing, filters, proxies or speed changes can require encoding. Chapter and track metadata support varies by container.
- RIFE requires a separately installed compatible executable and model. Keep space for generated footage. Cleanup timeline adoption is restricted to verified constant-frame-rate cases. Variable-frame-rate workflows retain separate diagnostic and experimental repair paths.
- Keep original media and project files. A custom camera-flash WAV remains an external file referenced by the project.

## License and credits

The Shotcut-derived application is licensed under the GNU General Public License version 3 or later as specified in the applicable source notices. Third-party code and assets retain their own notices and terms. A distributed AppImage requires the applicable notices and corresponding source for the components it contains, including the build and packaging materials required by their licenses. [GPL text](COPYING) · [Upstream credits](https://shotcut.org/credits/)

The 21 imported Sonniss sounds retain their upstream license. Permission to redistribute them independently in a fork, source archive or AppImage remains unresolved. This build assembles its inputs locally for personal use.

For fork-specific bug reports, include the version or commit, Linux distribution, and reproducible steps. Use synthetic or licensed examples and remove private paths, credentials and project data before sharing logs. Issues reproducible in official Shotcut can be reported through its support channels. [Official Shotcut support](https://shotcut.org/howtos/)
