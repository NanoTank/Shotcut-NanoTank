#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank.
# SPDX-License-Identifier: GPL-3.0-or-later
"""Stage a disposable SDK runtime with counters in the Timeline QML."""

import argparse
from pathlib import Path
import shutil


def insert(text, old, new):
    if text.count(old) != 1:
        raise ValueError(f"expected exactly one QML instrumentation point: {old.strip()}")
    return text.replace(old, new)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("runtime", type=Path)
    parser.add_argument("destination", type=Path, help="new staging directory in an ignored build tree")
    args = parser.parse_args()
    runtime = args.runtime.resolve()
    data = runtime / "share/shotcut"
    timeline = data / "qml/views/timeline"
    root = (timeline / "timeline.qml").read_text()
    track = (timeline / "Track.qml").read_text()
    root = insert(root, "    id: root\n", """    id: root
    property var phase1LayoutProbe: ({
        passes: 0, lookups: 0, durationReads: 0, positionWrites: 0,
        startBinding: 0, durationBinding: 0, elapsedMs: 0
    })
""")
    track = insert(track, "    function applyClipLayout() {",
                   """    function applyClipLayout() {
        const probe = root.phase1LayoutProbe;
        ++probe.passes;
        const started = typeof timelineProbeClock === "undefined"
            ? Date.now() : timelineProbeClock.milliseconds();
        try {""")
    track = insert(track, "        layoutReady = true;\n    }",
                   """        layoutReady = true;
        } finally {
            const ended = typeof timelineProbeClock === "undefined"
                ? Date.now() : timelineProbeClock.milliseconds();
            probe.elapsedMs += ended - started;
        }
    }""")
    track = insert(track, "            const previous = repeater.itemAt(first - 1);",
                   "            ++probe.lookups;\n            const previous = repeater.itemAt(first - 1);")
    track = insert(track, "        for (let i = first; i < n; i++) {\n            const clip = repeater.itemAt(i);",
                   """        for (let i = first; i < n; i++) {
            ++probe.lookups;
            const clip = repeater.itemAt(i);""")
    duration_line = next(line for line in track.splitlines() if "frame +=" in line and ".clipDuration" in line)
    track = insert(track, duration_line, "            ++probe.durationReads;\n" + duration_line)
    start_line = next(line for line in track.splitlines() if ".laidOutStart = start;" in line)
    track = insert(track, start_line, "                ++probe.positionWrites;\n" + start_line)
    lookahead = "                const next = repeater.itemAt(i + 1);"
    if lookahead in track:
        track = insert(track, lookahead, "                ++probe.lookups;\n" + lookahead)
    for prop, field in (("clipStart", "startBinding"), ("clipDuration", "durationBinding")):
        line = next(line for line in track.splitlines() if line.strip().startswith(f"{prop}: "))
        expression = line.split(": ", 1)[1]
        track = insert(track, line, f"            {prop}: {{\n"
                       f"                ++root.phase1LayoutProbe.{field};\n"
                       f"                return {expression};\n"
                       "            }")

    dest = args.destination
    dest.mkdir()
    shutil.copytree(runtime / "bin", dest / "bin")
    staged_data = dest / "share/shotcut"
    shutil.copytree(data / "qml", staged_data / "qml")
    for path in data.iterdir():
        if path.name != "qml":
            (staged_data / path.name).symlink_to(path.resolve(), target_is_directory=path.is_dir())
    staged_timeline = staged_data / "qml/views/timeline"
    (staged_timeline / "timeline.qml").write_text(root)
    (staged_timeline / "Track.qml").write_text(track)


if __name__ == "__main__":
    main()
