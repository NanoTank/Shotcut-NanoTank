#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Exercise the export UI, then verify copied packets, timestamps and render phases."""
import argparse
import json
import os
from fractions import Fraction
from pathlib import Path

from workspace import Workspace


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("launcher", type=Path, help="AppRun or isolated application wrapper")
    parser.add_argument("--size", default="160x90")
    parser.add_argument("--fps", choices=("25", "30000/1001", "60000/1001"), default="25")
    parser.add_argument("--theme", choices=("dark", "light"), default="dark")
    parser.add_argument("--keep-for-review", action="store_true")
    args = parser.parse_args()
    workspace = Workspace("stream-copy", "packet-identity", manual=args.keep_for_review)
    work = workspace.path

    def run(command, **options):
        return workspace.run(command, check=True, timeout=60, **options)

    run(["ffmpeg", "-v", "error", "-f", "lavfi", "-i", f"testsrc2=size={args.size}:rate={args.fps}:duration=3",
         "-f", "lavfi", "-i", "sine=frequency=440:sample_rate=48000:duration=3",
         "-f", "lavfi", "-i", "sine=frequency=700:sample_rate=48000:duration=3",
         "-map", "0:v", "-map", "1:a", "-map", "2:a",
         "-vf", "select=not(mod(n\\,3))+not(mod(n\\,5))", "-fps_mode", "vfr", "-c:v", "libx264",
         "-preset", "ultrafast", "-threads", "2", "-c:a", "flac", "-metadata", "title=Original title", work / "source.mkv"])
    run(["ffmpeg", "-v", "error", "-f", "lavfi", "-i", "sine=frequency=950:duration=2",
         "-c:a", "flac", work / "external.flac"])
    appdata = work / "appdata"
    appdata.mkdir()
    profiles = {"25": "atsc_1080p_25", "30000/1001": "atsc_1080p_2997", "60000/1001": "atsc_1080p_5994"}
    profile = profiles[args.fps]
    (appdata / "shotcut.ini").write_text(
        f"language=en\ntheme={args.theme}\n[player]\nprofile={profile}\noldVideoOutput=true\n"
    )
    env = dict(os.environ, QT_QPA_PLATFORM="offscreen", QT_QUICK_BACKEND="software",
               SDL_AUDIODRIVER="dummy", SHOTCUT_WATCHDOG="1", SHOTCUT_NANOTANK_APPDATA=str(appdata),
               NANOTANK_INTEGRATION_WORK=str(work), NANOTANK_INTEGRATION_SELFTEST="1",
               NANOTANK_STREAM_COPY_SELFTEST="1")
    with (work / "application.log").open("wb") as log:
        workspace.run([args.launcher.resolve()], env=env, stdout=log, stderr=log, check=True, timeout=160)
    assert (work / "passed").is_file()

    def probe(path):
        return json.loads(run(["ffprobe", "-v", "error", "-show_streams", "-show_packets",
                               "-show_chapters", "-show_format", "-show_data_hash", "sha256",
                               "-of", "json", path], capture_output=True).stdout)

    def packets(data, index):
        timebase = Fraction(data["streams"][index]["time_base"])
        return [(packet["data_hash"], Fraction(packet["pts"]) * timebase)
                for packet in data["packets"] if packet["stream_index"] == index]

    source = probe(work / "source.mkv")
    external = probe(work / "external.flac")
    original = [packets(source, i) for i in range(3)] + [packets(external, 0)]
    assert len({b[1] - a[1] for a, b in zip(original[0], original[0][1:])}) > 2
    svt = probe(work / "svt.mkv")
    assert [stream["codec_name"] for stream in svt["streams"]] == ["av1", "aac"]
    regular = probe(work / "regular.mkv")
    assert [stream["codec_name"] for stream in regular["streams"]] == ["h264", "aac"]
    assert "Multiplexing selected streams" not in (work / "regular.mkv.log").read_text()
    mp3 = probe(work / "audio-only.mp3")
    assert [stream["codec_name"] for stream in mp3["streams"]] == ["mp3"]
    overview = probe(work / "mixed-overview.mkv")
    assert [stream["codec_name"] for stream in overview["streams"]] == ["h264", "flac", "aac", "opus"]
    assert [chapter["tags"]["title"] for chapter in overview["chapters"]] == ["Start", "Second chapter"]
    report = {}
    cases = [("remux.mkv", {i: i for i in range(4)}, 0, 4),
             ("video-encoded.mkv", {1: 1, 2: 2, 3: 3}, 1, 4),
             ("mixed.mkv", {0: 0, 1: 1, 3: 3}, 1, 4),
             ("excluded.mkv", {0: 0, 1: 1, 2: 3}, 0, 3),
             ("audio-encoded.mov", {0: 0}, 1, 2),
             ("audio-encoded.mp4", {0: 0}, 1, 2),
             ("reordered.mkv", {0: 0, 1: 3, 2: 1}, 0, 3)]
    for file, copied, renders, count in cases:
        data = probe(work / file)
        log = (work / (file + ".log")).read_text()
        streams = data["streams"]
        media = [stream for stream in streams if stream["codec_type"] in ("video", "audio")]
        assert len(media) == count and log.count("Rendering ") == renders, (file, log)
        assert "-c copy" in log, log
        chapters = [chapter["tags"]["title"] for chapter in data["chapters"]]
        assert chapters == ([] if file == "reordered.mkv" else ["Start", "Second chapter"]), (file, chapters)
        for index, source_index in copied.items():
            actual = packets(data, index)
            expected = original[source_index]
            assert [x[0] for x in actual] == [x[0] for x in expected], (file, index)
            for (_, pts), (_, source_pts) in zip(actual, expected):
                offset = 5 / Fraction(args.fps) if source_index == 3 else 0
                assert abs(pts - source_pts - offset) <= Fraction(1, 1000), (file, index, pts, source_pts)
        if file == "remux.mkv":
            assert data["format"]["tags"]["title"] == "Original title"
        if file == "mixed.mkv":
            assert data["format"]["tags"]["title"] == "Overridden title"
            assert streams[2]["codec_name"] == "aac" and streams[2]["disposition"]["comment"]
            assert streams[2]["disposition"]["default"] and streams[2]["channels"] == 2
            assert streams[2]["tags"]["title"] == "Audio commentary"
            assert streams[2]["tags"]["language"] == "eng"
        report[file] = {"copied_packet_counts": {i: len(original[source_index]) for i, source_index in copied.items()},
                        "render_passes": renders, "command": next(line for line in log.splitlines()
                                                                  if line.startswith("FFmpeg:"))}
    assert not list(work.glob(".shotcut-audio-*")), "temporary phase directory after export or cancel"
    (work / "results.json").write_text(json.dumps(report, indent=2))
    workspace.success()
    print(workspace.report_path)


if __name__ == "__main__":
    main()
