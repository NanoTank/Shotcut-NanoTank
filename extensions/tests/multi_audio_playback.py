#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 NanoTank.
"""Exercise the Qt timeline drop and capture PCM from the running Shotcut player."""
import argparse
import json
import os
from pathlib import Path

from workspace import ROOT, Workspace

TONES = (440, 1451, 947, 1213, 1531, 1877)


def exercise(args, count):
    workspace = Workspace("multi-audio-playback", f"{'baseline' if args.baseline else 'review'}-{count}",
                          manual=args.keep_for_review)
    work = workspace.path
    movie = work / "voices.mkv"
    ffmpeg = ["ffmpeg", "-v", "error"]
    if args.shotcut_export and count == 2:
        source = [*ffmpeg, "-stream_loop", "17", "-i", args.shotcut_export.resolve(),
                  "-map", "0:v:0", "-map", "0:a:3", "-map", "0:a:4", "-c", "copy"]
    else:
        source = [*ffmpeg, "-f", "lavfi", "-i", "testsrc2=size=160x90:rate=25:duration=35"]
        for tone in TONES[:count]:
            source += ["-f", "lavfi", "-i", f"sine=frequency={tone}:sample_rate=48000:duration=35"]
        for i in range(count + 1):
            source += ["-map", f"{i}:0"]
        source += ["-c:v", "ffv1", "-threads", "1", "-c:a", "pcm_s16le"]
    for i in range(count):
        source += [f"-metadata:s:a:{i}", f"title=Tone {TONES[i]}",
                   f"-disposition:a:{i}", "default" if i == 0 else "0"]
    workspace.run([*source, movie], check=True, timeout=30)

    data = work / "appdata"
    data.mkdir()
    (data / "shotcut.ini").write_text(
        "language=en\n[player]\nprofile=atsc_1080p_25\noldVideoOutput=true\n")
    env = dict(os.environ, QT_QPA_PLATFORM="xcb" if args.desktop else "offscreen",
               QT_QUICK_BACKEND="software", SDL_AUDIODRIVER="dummy", SHOTCUT_WATCHDOG="1",
               SHOTCUT_NANOTANK_APPDATA=str(data), NANOTANK_INTEGRATION_WORK=str(work),
               NANOTANK_INTEGRATION_SELFTEST="1", NANOTANK_MULTI_AUDIO_PLAYBACK_SELFTEST="1",
               NANOTANK_MULTI_AUDIO_STREAMS=str(count))
    if args.baseline:
        env["NANOTANK_MULTI_AUDIO_BASELINE"] = "1"
    launcher = args.appdir.resolve() / "AppRun" if args.appdir else ROOT / "extensions/build/run-local.sh"
    with (work / "application.log").open("wb") as log:
        workspace.run([launcher], env=env, stdout=log, stderr=log, check=True, timeout=65)
    report_path = work / "playback-report.json"
    report = json.loads(report_path.read_text())
    assert report["progress_while_choosing"] == args.baseline
    assert len(report["outputs"]) == len(report["normal_mix_solos"]) == count
    report["platform"] = env["QT_QPA_PLATFORM"]
    report_path.write_text(json.dumps(report, indent=2))
    workspace.success()
    print(workspace.path if args.keep_for_review else workspace.report_path, flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--appdir", type=Path)
    parser.add_argument("--shotcut-export", type=Path, help="Reuse the distinct tracks of the five-stream acceptance export")
    parser.add_argument("--baseline", action="store_true")
    parser.add_argument("--desktop", action="store_true")
    parser.add_argument("--keep-for-review", action="store_true")
    parser.add_argument("--streams", type=int, choices=(2, 3, 6), nargs="+", default=(2, 3, 6))
    args = parser.parse_args()
    for count in args.streams:
        exercise(args, count)


if __name__ == "__main__":
    main()
