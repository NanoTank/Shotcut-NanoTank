#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Test imported timeline chapters and packet identity through the export UI."""
import argparse
from fractions import Fraction
import json
import os
from pathlib import Path

from workspace import Workspace


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("launcher", type=Path)
    parser.add_argument("--cfr", action="store_true")
    args = parser.parse_args()
    workspace = Workspace("chapter-markers", "embedded-import")
    work = workspace.path
    source = "cfr.mkv" if args.cfr else "vfr.mkv"

    def run(command, **kwargs):
        return workspace.run(command, check=True, timeout=45, **kwargs)

    metadata = work / "chapters.txt"
    metadata.write_text(
        ";FFMETADATA1\n"
        "[CHAPTER]\nTIMEBASE=1/1000\nSTART=113\nEND=741\nTiTlE=Auftakt – Grüße 東京 #; 100%\ncomment=Source comment\n"
        "[CHAPTER]\nTIMEBASE=1/1000\nSTART=741\nEND=1801\nTITLE=Überblick & Musik\n"
        "[CHAPTER]\nTIMEBASE=1/1000\nSTART=1801\nEND=2923\ntitle=Schluss – Épilog\n"
    )
    for file, variable, chapters in (
        ("plain.mkv", False, False), ("cfr.mp4", False, True),
        ("cfr.mov", False, True), ("audio-lead.mkv", False, True), (source, not args.cfr, True),
    ):
        command = ["ffmpeg", "-v", "error", "-f", "lavfi", "-i",
                   "testsrc2=size=160x90:rate=25:duration=3",
                   "-f", "lavfi", "-i", "sine=frequency=440:sample_rate=48000:duration=3",
                   "-f", "lavfi", "-i", "sine=frequency=660:sample_rate=48000:duration=3"]
        if chapters:
            command += ["-f", "ffmetadata", "-i", metadata, "-map_chapters", "3"]
        command += ["-map", "0:v", "-map", "1:a", "-map", "2:a", "-c:v", "libx264",
                    "-preset", "ultrafast", "-threads", "2", "-c:a",
                    "pcm_s16le" if file.endswith(".mkv") else "aac"]
        if file == "audio-lead.mkv":
            command[3:3] = ["-itsoffset", "0.200"]
        if variable:
            command += ["-vf", "select=not(mod(n\\,3))+not(mod(n\\,5))", "-fps_mode", "vfr"]
        run([*command, work / file])

    data = work / "appdata"
    data.mkdir()
    (data / "shotcut.ini").write_text(
        "language=en\n[player]\nprofile=atsc_1080p_25\noldVideoOutput=true\npreviewHardwareDecoder=false\n[encode]\nfreeSpaceCheck=false\n"
    )
    env = dict(os.environ, QT_QPA_PLATFORM="offscreen", QT_QUICK_BACKEND="software",
               SDL_AUDIODRIVER="dummy", SHOTCUT_NANOTANK_APPDATA=str(data),
               NANOTANK_INTEGRATION_WORK=str(work), NANOTANK_INTEGRATION_SELFTEST="1",
               NANOTANK_CHAPTER_IMPORT_SELFTEST="1", NANOTANK_CHAPTER_IMPORT_SOURCE=source)
    with (work / "application.log").open("wb") as log:
        workspace.run([args.launcher.resolve()], env=env, stdout=log, stderr=log,
                      check=True, timeout=150)
    assert (work / "passed").is_file()

    def probe(file):
        return json.loads(run(["ffprobe", "-v", "error", "-show_chapters", "-show_packets",
                               "-show_data_hash", "sha256", "-of", "json", work / file],
                              capture_output=True).stdout)

    original = probe(source)
    report = {}
    for file, titles, times in (
        ("unchanged.mkv", ["Auftakt – Grüße 東京 #; 100%", "Überblick & Musik", "Schluss – Épilog"],
         [(113, 741), (741, 1801), (1801, 2923)]),
        ("edited.mkv", ["Renamed", "Überblick & Musik", "New"],
         [(113, 741), (840, 1900), (2400, None)]),
        ("disabled.mkv", [], []),
    ):
        result = probe(file)
        assert [c["tags"]["title"] for c in result["chapters"]] == titles, result["chapters"]
        if titles:
            assert result["chapters"][0]["tags"].get("COMMENT") == "Source comment", result["chapters"]
        for chapter, (start, end) in zip(result["chapters"], times):
            base = Fraction(chapter["time_base"])
            assert abs(chapter["start"] * base - Fraction(start, 1000)) <= Fraction(1, 1000), chapter
            if end is not None:
                assert abs(chapter["end"] * base - Fraction(end, 1000)) <= Fraction(1, 1000), chapter
        for index in range(3):
            packets = lambda payload: [p["data_hash"] for p in payload["packets"]
                                       if p["stream_index"] == index]
            assert packets(original) and packets(original) == packets(result), (file, index)
        log = (work / (file + ".log")).read_text()
        assert "-c copy" in log and "Rendering " not in log
        report[file] = {"chapters": result["chapters"], "packet_counts": {
            str(index): sum(p["stream_index"] == index for p in result["packets"])
            for index in range(3)}}
    (work / "chapter-import-results.json").write_text(json.dumps(report, indent=2))
    workspace.success()
    print(workspace.report_path)


if __name__ == "__main__":
    main()
