#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 NanoTank.
"""Exercise the Shotcut export dialog and inspect the resulting containers."""
import argparse
from fractions import Fraction
import json
import os
from pathlib import Path

from workspace import ROOT, Workspace


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--appdir", type=Path)
    args = parser.parse_args()
    launcher = (args.appdir.resolve() / "AppRun" if args.appdir else
                ROOT / "extensions/build/run-local.sh")
    probe = args.appdir.resolve() / "usr/bin/ffprobe" if args.appdir else "ffprobe"

    for profile, rate in (("atsc_1080p_25", Fraction(25)),
                          ("atsc_1080p_2997", Fraction(30000, 1001))):
        workspace = Workspace("chapter-markers", profile)
        work = workspace.path
        workspace.run(["ffmpeg", "-v", "error", "-f", "lavfi", "-i",
                       f"testsrc2=size=64x36:rate={rate}", "-f", "lavfi", "-i",
                       "sine=frequency=440:sample_rate=48000", "-frames:v", "80",
                       "-c:v", "ffv1", "-c:a", "pcm_s16le", "-threads", "1",
                       work / "source.mkv"], check=True, timeout=30)
        appdata = work / "appdata"
        appdata.mkdir()
        (appdata / "shotcut.ini").write_text(
            f"language=en\n[player]\nprofile={profile}\noldVideoOutput=true\n"
        )
        env = dict(os.environ, QT_QPA_PLATFORM="offscreen", QT_QUICK_BACKEND="software",
                   SDL_AUDIODRIVER="dummy", SHOTCUT_WATCHDOG="1",
                   SHOTCUT_NANOTANK_APPDATA=str(appdata), NANOTANK_INTEGRATION_WORK=str(work),
                   NANOTANK_INTEGRATION_SELFTEST="1", NANOTANK_CHAPTER_MARKERS_SELFTEST="1")
        with (work / "application.log").open("wb") as log:
            workspace.run([launcher], env=env, stdout=log, stderr=log, check=True, timeout=150)
        assert (work / "passed").read_text() == "passed\n"
        report = {}
        title = "Übergrößé 東京 #;=\\%1"
        for movie, titles, starts, end, codecs in (
            ("full.mkv", ["Start", "Start point", title, "Last"], [0, 6, 24, 42], 50,
             {"ffv1", "pcm_s16le"}),
            ("partial.mp4", ["Start", title], [0, 16], 27, {"h264", "aac"}),
            ("full.mov", ["Start", "Start point", title, "Last"], [0, 6, 24, 42], 50,
             {"mpeg4", "pcm_s16le"}),
            ("no-markers.mkv", [], [], 50, {"ffv1", "pcm_s16le"}),
            ("failed-remux.mkv", [], [], 6, {"ffv1"}),
        ):
            result = workspace.run([probe, "-v", "error", "-show_chapters", "-show_streams",
                                    "-show_format", "-of", "json", work / movie],
                                   capture_output=True, check=True, timeout=20)
            data = json.loads(result.stdout)
            chapters = data["chapters"]
            assert [c["tags"]["title"] for c in chapters] == titles, (movie, chapters)
            assert {s["codec_name"] for s in data["streams"]
                    if s["codec_type"] in {"video", "audio"}} == codecs, (movie, data["streams"])
            if movie != "failed-remux.mkv":
                assert data["format"]["tags"]["title"] == "Preserved metadata", (movie, data["format"])
                subtitles = [s for s in data["streams"] if s["codec_type"] == "subtitle"]
                assert {s["tags"]["language"] for s in subtitles} == {"eng", "spa"}, (movie, subtitles)
            tolerance = Fraction(1, 1000000000 if movie.endswith(".mkv") else 1000)
            for chapter, start, stop in zip(chapters, starts, starts[1:] + [end]):
                base = Fraction(chapter["time_base"])
                assert abs(chapter["start"] * base - start / rate) <= tolerance, (movie, chapter)
                assert abs(chapter["end"] * base - stop / rate) <= tolerance, (movie, chapter)
            report[movie] = {"chapters": chapters, "format": data["format"], "codecs": sorted(codecs)}
        assert not list(work.glob(".shotcut-chapters-*"))
        (work / "chapter-probe.json").write_text(json.dumps(report, indent=2, ensure_ascii=False))
        workspace.success()
        print(workspace.report_path)


if __name__ == "__main__":
    main()
