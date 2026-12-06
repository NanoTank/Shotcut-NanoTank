#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Exercise the installed Forward Only editor and native timeremap video/audio export."""
import argparse
import json
import math
import os
from pathlib import Path
import struct
import subprocess

from workspace import ROOT, Workspace


def exercise(workspace, bundle, command, environment, profile, export, portable, source_mode=False):
    work = workspace.path / (("source-" if source_mode else "") + profile)
    work.mkdir()
    fixture = workspace.path / ("source60.mkv" if source_mode else "source.mkv")
    (work / "source.mkv").symlink_to(fixture)
    (work / "shotcut.ini").write_text(
        f"language=de\n[player]\nprofile={profile}\noldVideoOutput=true\n"
    )
    env = dict(environment, NANOTANK_INTEGRATION_SELFTEST="1",
               NANOTANK_FORWARD_SPEED_SELFTEST=str(work), SHOTCUT_NANOTANK_APPDATA=str(work),
               XDG_CONFIG_HOME=str(work / "config"), XDG_DATA_HOME=str(work / "data"),
               XDG_CACHE_HOME=str(work / "cache"), XDG_STATE_HOME=str(work / "state"),
               TMPDIR=str(work))
    if source_mode:
        env["NANOTANK_SOURCE_SPEED_TEST"] = "1"
    if portable:
        # AppRun sets the bundle paths after it has called host coreutils.
        env.pop("LD_LIBRARY_PATH", None)
    with (work / "application.log").open("wb") as log:
        workspace.run(command(work), cwd=work, env=env, stdin=subprocess.DEVNULL,
                      stdout=log, stderr=log, check=True, timeout=90)
    if not (work / "passed.txt").exists():
        raise RuntimeError(f"Qt editor selftest did not finish: {work / 'application.log'}")
    if not export:
        return

    movie = work / "export.mkv"
    with (work / "export.log").open("wb") as log:
        workspace.run([str(bundle / "bin/melt-7"), str(work / "ramp.mlt"), "-consumer",
                       f"avformat:{movie}", "vcodec=ffv1", "acodec=pcm_s16le",
                       "pix_fmt=yuv420p", "width=64", "height=36", "real_time=-1", "threads=1"],
                      env=environment, stdout=log, stderr=log, check=True, timeout=90)

    def video(path):
        return workspace.run(["ffmpeg", "-v", "error", "-i", str(path), "-an",
                              "-vf", "crop=2:36,format=yuv420p", "-f", "rawvideo", "-"],
                             stdout=subprocess.PIPE, check=True, timeout=60).stdout

    original = video(fixture)
    rendered = video(movie)
    frame_bytes = 2 * 36 * 3 // 2

    def signature(data, frame):
        offset = frame * frame_bytes
        return data[offset + 8], data[offset + 62]

    if source_mode:
        floating = [float(value) for value in (work / "source-positions.txt").read_text().splitlines()]
        assert len(floating) == 77, "40 seconds should produce 77 output frames"
        rate = 19 / 125
        ramp = math.log(20) / rate
        braking = ramp + 750 / 20
        duration = braking + ramp

        def analytical_source(time):
            if time < ramp:
                return 250 + math.expm1(rate * time) / rate
            if time < braking:
                return 375 + 20 * (time - ramp)
            return 1125 - 20 * math.expm1(-rate * (time - braking)) / rate

        assert round(duration) == len(floating)
        assert max(abs(position - analytical_source(i * duration / len(floating)))
                   for i, position in enumerate(floating)) < 0.5, "quantized source-time mapping"
        middle = [int(position) for position in floating]
        assert middle[0] == 250 and middle[-1] == 1249
        assert all(a < b for a, b in zip(middle, middle[1:])), "repeated source frame"
        positions = list(range(250)) + middle + list(range(1250, 1500))
        assert len(rendered) == len(positions) * frame_bytes, "contiguous export duration"
        for frame, position in enumerate(positions):
            assert signature(rendered, frame) == signature(original, position), (
                f"wrong source frame {position} at output {frame}")
        return

    positions = [int(value) for value in (work / "source-frames.txt").read_text().splitlines()]
    assert len(rendered) == 363 * frame_bytes and len(positions) == 351, "export length or mapping size"
    for frame, position in enumerate(positions):
        expected = signature(original, position)
        actual = signature(rendered, frame)
        assert actual == expected, f"video sample at output {frame}, source {position}: {actual} != {expected}"
    assert all(signature(rendered, n)[0] >= 230 for n in range(351, 363)), "neighbor moved or modified"

    pcm = workspace.run(["ffmpeg", "-v", "error", "-i", str(movie), "-vn",
                         "-ac", "1", "-ar", "48000", "-f", "s16le", "-"],
                        stdout=subprocess.PIPE, check=True, timeout=60).stdout

    def max_amplitude(first, last):
        return max(abs(sample) for sample, in struct.iter_unpack("<h", pcm[first * 3840:last * 3840]))

    assert len(pcm) == 363 * 3840, "export audio length"
    assert max_amplitude(4, 25) > 100 and max_amplitude(320, 345) > 100, "audible ramp edges"
    assert max_amplitude(130, 215) == 0, "native MLT mutes speeds above 10×"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    package = parser.add_mutually_exclusive_group()
    package.add_argument("--appimage", type=Path)
    package.add_argument("--appdir", type=Path, help="Reuse an already extracted AppImage")
    parser.add_argument("--desktop", action="store_true", help="Use the session's display")
    args = parser.parse_args()
    workspace = Workspace("speed-ramp", "forward-speed")
    work = workspace.path
    env = dict(os.environ, SDL_AUDIODRIVER="dummy")
    if not args.desktop:
        env.update(QT_QPA_PLATFORM="offscreen", QT_QUICK_BACKEND="software")
    appdir = args.appdir.resolve() if args.appdir else None
    image = args.appimage.resolve() if args.appimage else None
    if image:
        workspace.run([str(image), "--appimage-extract"], cwd=work,
                      stdout=subprocess.DEVNULL, check=True, timeout=90)
        appdir = work / "squashfs-root"
    if appdir:
        bundle = appdir / "usr/bin"
        launcher = appdir / "AppRun"
        relative_qml = Path("qml/filters/speed")
        for name in ("ForwardSpeedEditor.qml", "SpeedUI.qml", "ui_forward.qml", "meta_forward.qml"):
            source = ROOT / "src" / relative_qml / name
            packaged = bundle / "share/shotcut" / relative_qml / name
            assert packaged.read_bytes() == source.read_bytes(), f"packaged QML differs: {name}"

        version_env = dict(env, SHOTCUT_NANOTANK_APPDATA=str(work / "version-data"),
                           QT_QPA_PLATFORM="offscreen", TMPDIR=str(work))
        version_env.pop("LD_LIBRARY_PATH", None)
        version_command = [str(image), "--appimage-extract-and-run"] if image else [str(launcher)]
        version = workspace.run([*version_command, "--version"],
                                cwd=work, env=version_env, capture_output=True,
                                check=True, timeout=90)
        (work / "version.log").write_bytes(version.stdout + version.stderr)
        assert b"26.11.15" in version.stdout, "unexpected AppImage version"

        def command(_data):
            return [str(launcher)]
    else:
        bundle = ROOT / ".local-sdk/runtime/Shotcut.app"
        install = ROOT / "build/integration-install"

        def command(data):
            return [str(install / "bin/shotcut"), "--appdata", str(data), "--noupgrade"]

    repository = work / "mlt"
    repository.mkdir()
    for module in (bundle / "lib/mlt-7").iterdir():
        (repository / module.name).symlink_to(module)
    if not appdir:
        for module in (install / "lib/mlt-7").iterdir():
            target = repository / module.name
            if target.is_symlink():
                target.unlink()
            target.symlink_to(module)
    env.update(LD_LIBRARY_PATH=str(bundle / "lib"), MLT_REPOSITORY=str(repository),
               MLT_DATA=str(bundle / "share/mlt-7"),
               MLT_PROFILES_PATH=str(bundle / "share/mlt-7/profiles"),
               QT_PLUGIN_PATH=str(bundle / "lib/qt6"), QML_IMPORT_PATH=str(bundle / "lib/qml"),
               FREI0R_PATH=str(bundle / "lib/frei0r-1"), LADSPA_PATH=str(bundle / "lib/ladspa"))

    workspace.run(["ffmpeg", "-v", "error", "-f", "lavfi", "-i",
                   "nullsrc=s=64x36:r=25,geq=lum='if(lt(Y,H/2),32+mod(N,128),32+floor(N/128))':cb=128:cr=128",
                   "-f", "lavfi", "-i", "sine=frequency=440:sample_rate=48000",
                   "-t", "320", "-c:v", "ffv1", "-threads", "1", "-c:a", "pcm_s16le",
                   "-colorspace", "bt709", "-color_primaries", "bt709", "-color_trc", "bt709",
                   "-color_range", "tv",
                   str(work / "source.mkv")], check=True, timeout=90)
    exercise(workspace, bundle, command, env, "atsc_1080p_25", export=True,
             portable=bool(appdir))
    exercise(workspace, bundle, command, env, "atsc_1080p_2997", export=False,
             portable=bool(appdir))
    workspace.run(["ffmpeg", "-v", "error", "-i", str(work / "source.mkv"), "-t", "60",
                   "-c:v", "copy", "-c:a", "pcm_s16le", str(work / "source60.mkv")], check=True, timeout=60)
    exercise(workspace, bundle, command, env, "atsc_1080p_25", export=True,
             portable=bool(appdir), source_mode=True)
    exercise(workspace, bundle, command, env, "atsc_1080p_2997", export=False,
             portable=bool(appdir), source_mode=True)
    report = {"25fps": "Qt, XML, preview, every video frame and PCM verified",
              "30000/1001fps": "Qt, XML, preview and 5s rounded to 150 frames",
              "source_time": "25fps 60s fixture and contiguous export, 30000/1001fps resize and XML",
              "desktop": args.desktop, "appimage": bool(args.appimage), "appdir": bool(args.appdir)}
    (work / "passed.json").write_text(json.dumps(report, indent=2) + "\n")
    workspace.success()
    print(report)
    print("Reports:", workspace.report_path)


if __name__ == "__main__":
    main()
