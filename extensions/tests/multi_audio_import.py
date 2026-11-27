#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 NanoTank.
"""Verify the export/import/edit/export round trip using the Shotcut UI."""
import argparse
import array
from fractions import Fraction
import json
import os
from pathlib import Path
import shutil

from multi_audio import acceptance, FREQUENCIES, level
from workspace import ROOT, Workspace


def exercise(appdir, profile, fps, fixtures, keep):
    workspace = Workspace("multi-audio-import", profile, manual=keep)
    work = workspace.path
    launcher = appdir / "AppRun" if appdir else ROOT / "extensions/build/run-local.sh"
    probe = appdir / "usr/bin/ffprobe" if appdir else "ffprobe"

    def run(args, **kwargs):
        return workspace.run(args, check=True, timeout=30, **kwargs)

    if fixtures:
        for name in ("three.mov", "two.mp4"):
            shutil.copy2(fixtures / name, work / name)
    else:
        acceptance(appdir, profile, fps, False, None, work)

    tones = (541, 809, 1187, 1637, 1999, 2273)
    ffmpeg = ["ffmpeg", "-v", "error"]
    synthesis = [*ffmpeg, "-f", "lavfi", "-i", f"testsrc2=size=64x36:rate={fps}:duration=2"]
    for index, tone in enumerate(tones):
        if index == 1:
            synthesis += ["-itsoffset", "0.400"]
        duration = "1.2" if index == 1 else "2"
        synthesis += ["-f", "lavfi", "-i", f"sine=frequency={tone}:sample_rate=48000:duration={duration}"]
    for index in range(len(tones) + 1):
        synthesis += ["-map", f"{index}:0"]
    for index in range(len(tones)):
        synthesis += [f"-metadata:s:a:{index}", f"title=Variant {index + 1}",
                      f"-metadata:s:a:{index}", "language=spa", f"-disposition:a:{index}",
                      "default" if index == 1 else "0"]
    run([*synthesis, "-c:v", "ffv1", "-threads", "1", "-c:a", "pcm_s16le", work / "shifted.mkv"])

    appdata = work / "appdata"
    appdata.mkdir()
    (appdata / "shotcut.ini").write_text(
        f"language=en\n[player]\nprofile={profile}\noldVideoOutput=true\n")
    env = dict(os.environ, QT_QPA_PLATFORM="offscreen", QT_QUICK_BACKEND="software",
               SDL_AUDIODRIVER="dummy", SHOTCUT_WATCHDOG="1", SHOTCUT_NANOTANK_APPDATA=str(appdata),
               NANOTANK_INTEGRATION_WORK=str(work), NANOTANK_INTEGRATION_SELFTEST="1",
               NANOTANK_MULTI_AUDIO_IMPORT_SELFTEST="1")
    with (work / "application.log").open("wb") as log:
        workspace.run([launcher], env=env, stdout=log, stderr=log, check=True, timeout=180)
    assert (work / "passed").read_text() == "passed\n"

    def inspect(file):
        return json.loads(run([probe, "-v", "error", "-show_streams", "-show_format",
                               "-of", "json", work / file], capture_output=True).stdout)

    def audio(file, index):
        pcm = run([*ffmpeg, "-i", work / file, "-map", f"0:a:{index}", "-ac", "1",
                   "-ar", "48000", "-f", "f32le", "pipe:1"], capture_output=True).stdout
        result = array.array("f")
        result.frombytes(pcm)
        return result

    roundtrip = inspect("roundtrip.mkv")
    combined = inspect("combined.mkv")
    measured = {}
    for filename, data, names in (
            ("roundtrip.mkv", roundtrip, ("Deutsch", "English", "Music")),
            ("combined.mkv", combined, ("Deutsch", "English", "Music",
                                       *(f"Variant {i + 1}" for i in range(6))))):
        streams = [s for s in data["streams"] if s["codec_type"] == "audio"]
        assert len(streams) == len(names)
        assert [s["tags"]["title"] for s in streams] == list(names)
        assert [s["tags"].get("language", "und") for s in streams] == [
            "deu", "eng", "und", *(["spa"] * (len(names) - 3))]
        assert [s["disposition"]["default"] for s in streams] == [0, 1] + [0] * (len(names) - 2)
        lengths = set()
        signal = []
        start = float((round(2 * fps) + 3) / fps)
        for i in range(len(streams)):
            samples = audio(filename, i)
            lengths.add(len(samples))
            if i < 3:
                original = audio("three.mov", i)
                for j in range(4):
                    actual = level(samples, FREQUENCIES[j], .56, .74)
                    reference = level(original, FREQUENCIES[j], .56, .74)
                    expected = reference * (10 ** (-6 / 20) if i == 0 else 1)
                    assert abs(expected - actual) < .003, (filename, i, j, actual, expected)
                signal.append([level(samples, f, .56, .74) for f in FREQUENCIES])
            else:
                values = [level(samples, f, start + .55, start + .72) for f in tones]
                assert all(value > .08 if j == i - 3 else value < .003 for j, value in enumerate(values)), values
                if i == 4:
                    assert level(samples, tones[1], start + .1, start + .32) < .002
                    assert level(samples, tones[1], start + .44, start + .53) > .08
                    assert level(samples, tones[1], start + 1.68, start + 1.83) < .002
                signal.append(values)
        assert len(lengths) == 1, (filename, lengths)
        measured[filename] = {"ffprobe": data, "tones": signal, "samples": lengths.pop()}

    (work / "multi-audio-import-report.json").write_text(json.dumps(measured, indent=2, ensure_ascii=False))
    workspace.success()
    print(workspace.path if keep else workspace.report_path, flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--appdir", type=Path)
    parser.add_argument("--fixtures-25", type=Path)
    parser.add_argument("--fixtures-2997", type=Path)
    parser.add_argument("--keep-for-review", action="store_true")
    args = parser.parse_args()
    for profile, fps, fixtures in (
            ("atsc_1080p_25", Fraction(25), args.fixtures_25),
            ("atsc_1080p_2997", Fraction(30000, 1001), args.fixtures_2997)):
        exercise(args.appdir.resolve() if args.appdir else None, profile, fps, fixtures, args.keep_for_review)


if __name__ == "__main__":
    main()
