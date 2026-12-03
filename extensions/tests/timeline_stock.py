#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank.
# SPDX-License-Identifier: GPL-3.0-or-later
"""Black-box startup, split, undo, redo, save and shutdown on an isolated X11 display."""

import argparse
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import time
import xml.etree.ElementTree as ET

from timeline_diagnostics import fixture, process_sample, project_signature, stats
from workspace import Workspace


def xdo(*args):
    return subprocess.run(["xdotool", *(str(arg) for arg in args)], check=True,
                          capture_output=True, text=True, timeout=5).stdout.strip()


def wait_for(predicate, child, seconds=30):
    until = time.monotonic() + seconds
    while time.monotonic() < until:
        result = predicate()
        if result:
            return result
        if child.poll() is not None:
            raise RuntimeError(f"Shotcut exited with status {child.returncode}")
        time.sleep(.025)
    raise TimeoutError("expected GUI state was not observed")


def find_window():
    try:
        # The temporary filename is intentionally unique on the isolated display.
        return xdo("search", "--onlyvisible", "--name", "fixture.*Shotcut").splitlines()[0]
    except (subprocess.CalledProcessError, IndexError):
        return None


def count_entries(path):
    try:
        root = ET.parse(path).getroot()
    except (OSError, ET.ParseError):
        return -1
    return sum(len(playlist.findall("entry")) for playlist in root.findall("playlist")
               if any(prop.attrib.get("name") in {"shotcut:audio", "shotcut:video"}
                      for prop in playlist.findall("property")))


def time_as_frame(value):
    if ":" not in value:
        return int(value)
    hours, minutes, seconds = value.split(":")
    return round((int(hours) * 3600 + int(minutes) * 60 + float(seconds)) * 25)


def first_audio_start(path):
    try:
        root = ET.parse(path).getroot()
    except (OSError, ET.ParseError):
        return None
    for playlist in root.findall("playlist"):
        if not any(prop.attrib.get("name") == "shotcut:audio" for prop in playlist.findall("property")):
            continue
        position = 0
        for item in playlist:
            if item.tag == "blank":
                position += time_as_frame(item.attrib["length"])
            elif item.tag == "entry":
                first = time_as_frame(item.attrib["in"])
                if first == 0:
                    return position
                position += time_as_frame(item.attrib["out"]) - first + 1
    return None


def drag_audio(window, project, child, edge):
    xdo("mousemove", 178, 799, "mousedown", 1)
    for position in (187, 194, 203, 210, 216):
        xdo("mousemove", position, 799)
        time.sleep(.025)
    if edge:
        xdo("mousemove", 1210, 799)
        time.sleep(.2)
        xdo("mousemove", 210, 799)
        time.sleep(.06)
    start = time.monotonic()
    xdo("mouseup", 1)
    wait_for(lambda: "*" in xdo("getwindowname", window), child, seconds=4)
    commit = (time.monotonic() - start) * 1000
    xdo("key", "ctrl+s")
    position = wait_for(lambda: first_audio_start(project), child, seconds=10)
    if position > (400 if edge else 52):
        raise RuntimeError(f"audio moved outside the expected range, frame {position}")
    return commit, position


def save_after_edit(window, project, child):
    wait_for(lambda: "*" in xdo("getwindowname", window), child, seconds=30)
    # Xvfb has no window manager to restore focus when the progress dialog closes.
    xdo("windowfocus", window, "key", "ctrl+s")
    wait_for(lambda: "*" not in xdo("getwindowname", window), child, seconds=20)
    return project_signature(project)


def audio_starts(signature):
    position = 0
    result = []
    for row in signature["A1"]:
        if row[0] == "blank":
            position += row[1]
        else:
            first, last = row[1]
            result.append((first, position))
            position += last - first + 1
    return result


def drag_selected_audio(window, project, child, modifier):
    # Points inside the third and fifth audio cuts at the default zoom.
    anchor, other, y = 282, 386, 799
    xdo("mousemove", 178, y, "click", 1)
    xdo("mousemove", anchor, y, "click", 1)
    xdo("keydown", "Control_L", "keydown", "Alt_L", "mousemove", other, y, "click", 1,
        "keyup", "Alt_L", "keyup", "Control_L")
    time.sleep(.6)  # Keep the second press on the anchor outside the double-click window.
    if modifier:
        xdo("keydown", "Control_L", "keydown", "Alt_L")
    xdo("mousemove", anchor, y, "mousedown", 1)
    for delta in (7, 16, 23, 38, 56, 73):
        xdo("mousemove", anchor + delta, y)
        time.sleep(.035)
    xdo("mouseup", 1)
    if modifier:
        xdo("keyup", "Alt_L", "keyup", "Control_L")
    return save_after_edit(window, project, child)


def run_gui(directory, command, clips, repeats, scenario, snap, ripple):
    project = directory / "fixture.mlt"
    appdata = directory / "app"
    env = os.environ.copy()
    env.pop("QT_QUICK_BACKEND", None)
    env.update(QT_QPA_PLATFORM="xcb", LIBGL_ALWAYS_SOFTWARE="1", SHOTCUT_WATCHDOG="1",
               SHOTCUT_NANOTANK_APPDATA=str(appdata), XDG_CONFIG_HOME=str(appdata / "config"),
               XDG_DATA_HOME=str(appdata / "data"), XDG_CACHE_HOME=str(appdata / "cache"),
               XDG_STATE_HOME=str(appdata / "state"), SDL_AUDIODRIVER="dummy", LANG="C.UTF-8")
    appdata.mkdir()
    settings = ("[player]\noldVideoOutput=true\npreviewHardwareDecoder=false\n"
                "[timeline]\nthumbnails=true\nwaveforms=true\n")
    if scenario != "edit":
        settings += f"trackHeight=30\nsnap={snap}\nripple={ripple}\n"
    (appdata / "shotcut.ini").write_text(settings)
    measurements = {name: [] for name in ("open", "split", "undo", "redo", "save")}
    resources = []
    with (directory / "application.log").open("wb") as log:
        begin = time.monotonic()
        child = subprocess.Popen([command, "--appdata", str(appdata), "--noupgrade", str(project)],
                                 cwd=directory, env=env, stdout=log, stderr=subprocess.STDOUT)
        try:
            window = wait_for(find_window, child, seconds=120)
            measurements["open"].append((time.monotonic() - begin) * 1000)
            pid = int(xdo("getwindowpid", window))
            xdo("windowsize", window, 1280, 900, "windowfocus", window)
            time.sleep(2)

            action_log = appdata / "shotcut-log.txt"

            def measure(name, action, confirm):
                start = time.monotonic()
                xdo(*action)
                wait_for(confirm, child, seconds=10)
                measurements[name].append((time.monotonic() - start) * 1000)
                resources.append(process_sample(pid))

            def await_action(phrase):
                offset = action_log.stat().st_size

                def seen():
                    with action_log.open("rb") as source:
                        source.seek(offset)
                        return phrase in source.read()

                return seen

            drag_positions = []
            if scenario != "edit":
                measurements["drag_audio"] = []
            for _ in range(repeats):
                if scenario == "selection":
                    before = project_signature(project)
                    reference = drag_selected_audio(window, project, child, modifier=False)
                    expected = {4: 160, 8: 264}
                    reference_positions = dict(audio_starts(reference))
                    if any(reference_positions.get(key) != value for key, value in expected.items()):
                        raise RuntimeError(f"unmodified drag missed frames {expected}")
                    xdo("key", "ctrl+z")
                    if save_after_edit(window, project, child) != before:
                        raise RuntimeError("undo did not restore the selection fixture")
                    actual = drag_selected_audio(window, project, child, modifier=True)
                    moved = {key: value for key, value in audio_starts(actual) if key in expected}
                    drag_positions.append(moved)
                    if actual != reference:
                        raise RuntimeError(f"modifier changed moved clips or positions: "
                                           f"expected {expected}, got {moved}")
                    xdo("key", "ctrl+z")
                    if save_after_edit(window, project, child) != before:
                        raise RuntimeError("undo did not restore the selection fixture")
                    xdo("key", "ctrl+shift+z")
                    if save_after_edit(window, project, child) != reference:
                        raise RuntimeError("redo did not restore the moved clips")
                    xdo("key", "ctrl+z")
                    if save_after_edit(window, project, child) != before:
                        raise RuntimeError("second undo did not restore the selection fixture")
                    continue
                if scenario != "edit":
                    commit, position = drag_audio(window, project, child, scenario == "edge")
                    measurements["drag_audio"].append(commit)
                    drag_positions.append(position)
                    resources.append(process_sample(pid))
                    xdo("key", "ctrl+z")
                    save_after_edit(window, project, child)
                    wait_for(lambda: first_audio_start(project) == 0, child, seconds=10)
                    continue
                # On the default 1280x900 Editing layout these positions are
                # inside the first timeline clip and its ruler. File validation
                # below catches any layout drift or shortcut that did not land.
                xdo("mousemove", 177, 699, "click", 1, "mousemove", 178, 738, "click", 1)
                measure("split", ["key", "s"], await_action(b"SplitCommand::redo"))
                measure("undo", ["key", "ctrl+z"], await_action(b"SplitCommand::undo"))
                measure("redo", ["key", "ctrl+shift+z"], await_action(b"SplitCommand::redo"))
                measure("save", ["key", "ctrl+s"], lambda: count_entries(project) == clips + 1)
                undo_seen = await_action(b"SplitCommand::undo")
                xdo("key", "ctrl+z")
                wait_for(undo_seen, child, seconds=10)
                xdo("key", "ctrl+s")
                wait_for(lambda: count_entries(project) == clips, child, seconds=10)
            xdo("key", "ctrl+q")
            status = child.wait(timeout=15)
            if status:
                raise RuntimeError(f"Shotcut exited with status {status}")
        finally:
            if child.poll() is None:
                child.terminate()
                try:
                    child.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    child.kill()
                    child.wait(timeout=5)
    result = {"clips": clips, "scenario": scenario, "snap": snap, "ripple": ripple,
              "drag_positions": drag_positions,
              "operations_ms": {name: stats(samples)
                                for name, samples in measurements.items() if samples},
              "peak_sample_rss_mib": max((row[1] / (1024 * 1024) for row in resources), default=None),
              "peak_sample_threads": max((row[2] for row in resources), default=None)}
    (directory / "stock.json").write_text(json.dumps(result, indent=2) + "\n")


def main():
    if len(sys.argv) > 2 and sys.argv[1] == "--drive":
        run_gui(Path(sys.argv[2]), sys.argv[3], int(sys.argv[4]), int(sys.argv[5]), *sys.argv[6:9])
        return 0
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--executable", type=Path, required=True)
    parser.add_argument("--clips", type=int, nargs="+", default=[10, 50, 100, 250, 500, 1000])
    parser.add_argument("--resolution", type=int, choices=[720, 1080, 2160], default=2160)
    parser.add_argument("--scenario", choices=["edit", "audio", "edge", "selection"], default="edit")
    parser.add_argument("--snap", choices=["true", "false"], default="true")
    parser.add_argument("--ripple", choices=["true", "false"], default="false")
    parser.add_argument("--repeats", type=int, default=3)
    args = parser.parse_args()
    if not shutil.which("xvfb-run") or not shutil.which("xdotool"):
        parser.error("xvfb-run and xdotool are required")
    if min(args.clips) < 4 or args.repeats < 1:
        parser.error("at least four clips and one repetition are required")
    if args.scenario == "selection" and (min(args.clips) < 10
                                         or args.snap != "false" or args.ripple != "true"):
        parser.error("selection requires at least ten clips, --snap false and --ripple true")
    failed = False
    for clips in args.clips:
        work = Workspace("timeline", f"stock-p{args.resolution}-c{clips}")
        try:
            track_count = 4 if args.scenario == "edit" else 2
            fixture(work, work.path, clips, track_count, args.resolution, "shared", "h264", 0)
            with (work.path / "driver.log").open("wb") as log:
                result = work.run(["xvfb-run", "-a", "-s", "-screen 0 1280x900x24", sys.executable,
                                   __file__, "--drive", str(work.path), str(args.executable.resolve()),
                                   str(clips), str(args.repeats), args.scenario, args.snap, args.ripple],
                                  stdout=log, stderr=subprocess.STDOUT, timeout=220)
            passed = result.returncode == 0 and (work.path / "stock.json").is_file()
            if passed:
                work.success()
            else:
                failed = True
            print(f"{clips} {'PASS' if passed else 'FAIL'} {work.id}", flush=True)
        finally:
            work.finish()
    return failed


if __name__ == "__main__":
    sys.exit(main())
