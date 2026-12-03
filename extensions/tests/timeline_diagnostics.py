#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank.
# SPDX-License-Identifier: GPL-3.0-or-later
"""Generate synthetic timelines and run the instrumented Shotcut application."""

import argparse
import hashlib
import itertools
import json
import math
import os
import signal
from pathlib import Path
import statistics
import struct
import subprocess
import sys
import time
import xml.etree.ElementTree as ET

from workspace import Workspace


def properties(parent, **values):
    for name, value in values.items():
        ET.SubElement(parent, "property", name=name.replace("__", ":")).text = str(value)


def fixture(workspace, path, clips, tracks, resolution, source_mode, codec, long_cuts):
    width, height = {720: (1280, 720), 1080: (1920, 1080), 2160: (3840, 2160)}[resolution]
    media = path / "media"
    media.mkdir()
    encoder = {"h264": "libx264", "h265": "libx265"}[codec]
    video = f"testsrc2=size={width}x{height}:rate=25"
    if long_cuts:
        # A low bitrate sequence keeps the 40-minute file practical to regenerate.
        video = f"color=color=0x28436a:size={width}x{height}:rate=25"
    with (path / "media.log").open("wb") as log:
        command = ["ffmpeg", "-nostdin", "-v", "error", "-f", "lavfi", "-i", video,
                   "-f", "lavfi", "-i", "sine=frequency=440:sample_rate=48000", "-t", "4",
                   "-c:v", encoder, "-threads", "2", "-preset", "ultrafast", "-g", "25"]
        if codec == "h265":
            command += ["-x265-params", "pools=2:frame-threads=2:log-level=error", "-tag:v", "hvc1"]
        workspace.run([*command, "-c:a", "aac", "-movflags", "+faststart", str(media / "base.mp4")],
                      stdout=log, stderr=subprocess.STDOUT, timeout=90, check=True)
        if long_cuts:
            workspace.run(
                ["ffmpeg", "-nostdin", "-v", "error", "-stream_loop", "599", "-i",
                 str(media / "base.mp4"), "-t", "2400", "-c", "copy", "-movflags",
                 "+faststart", str(media / "long.mp4")],
                stdout=log, stderr=subprocess.STDOUT, timeout=120, check=True,
            )
    payload = (media / "base.mp4").read_bytes() if source_mode == "files" else None
    root = ET.Element("mlt", {"LC_NUMERIC": "C", "title": "Shotcut", "producer": "main_bin"})
    ET.SubElement(root, "profile", description=f"{resolution}p25", width=str(width),
                  height=str(height), progressive="1", sample_aspect_num="1",
                  sample_aspect_den="1", display_aspect_num="16", display_aspect_den="9",
                  frame_rate_num="25", frame_rate_den="1", colorspace="709")
    properties(ET.SubElement(root, "playlist", id="main_bin"), xml_retain=1,
               shotcut__colorTransfer="sdr")
    length = 60000 if long_cuts else math.ceil(clips / tracks) * 52
    properties(ET.SubElement(root, "producer", id="black", out=str(length - 1)),
               resource="0", mlt_service="color", length=length, eof="pause")
    background = ET.SubElement(root, "playlist", id="background")
    ET.SubElement(background, "entry", producer="black", out=str(length - 1))
    # One shared parent per media type. For distinct sources, change a valid
    # trailing MP4 free box so filesystem identity and Shotcut file hashes differ.
    parents = set()
    for i in range(clips):
        track = i % tracks
        audio = track % 2 == 0 and not long_cuts
        source = ("audio" if audio else "video") if source_mode == "shared-parent" else f"clip{i}"
        parent = f"chain_{source}"
        if parent in parents:
            continue
        parents.add(parent)
        resource = f"media/{source}.mp4" if source_mode == "files" else "media/base.mp4"
        if long_cuts:
            resource = "media/long.mp4"
        if source_mode == "files" and not long_cuts:
            (path / resource).write_bytes(payload + struct.pack(">I4sQ", 16, b"free", i))
        properties(ET.SubElement(root, "chain", id=parent, out=str(length - 1 if long_cuts else 99)),
                   resource=resource, mlt_service="avformat", length=length if long_cuts else 100, eof="pause", audio_index=1,
                   **({"video_index": -1} if audio else {"video_index": 0}))

    for track in range(tracks):
        audio = track % 2 == 0 and not long_cuts
        playlist = ET.SubElement(root, "playlist", id=f"track{track}")
        properties(playlist, shotcut__name=f"{'A' if audio else 'V'}{track // 2 + 1}",
                   **{"shotcut__audio" if audio else "shotcut__video": 1})
        for i in range(track, clips, tracks):
            source = ("audio" if audio else "video") if source_mode == "shared-parent" else f"clip{i}"
            offset = 0 if long_cuts else i % 51
            ET.SubElement(playlist, "entry", producer=f"chain_{source}",
                          **{"in": str(offset), "out": str(length - 1 if long_cuts else offset + 23)})
            if not long_cuts:
                ET.SubElement(playlist, "blank", length="28")
    tractor = ET.SubElement(root, "tractor", id="tractor", shotcut="1", out=str(length - 1))
    properties(tractor, shotcut__timeline=1, shotcut__projectAudioChannels=2)
    ET.SubElement(tractor, "track", producer="background")
    for track in range(tracks):
        attrs = {"hide": "video"} if track % 2 == 0 and not long_cuts else {}
        ET.SubElement(tractor, "track", producer=f"track{track}", **attrs)
        properties(ET.SubElement(tractor, "transition", **{"in": "0", "out": str(length - 1)}),
                   mlt_service="mix", a_track=0, b_track=track + 1, always_active=1, sum=1)
    ET.ElementTree(root).write(path / "fixture.mlt", encoding="utf-8", xml_declaration=True)
    (path / "warm.mlt").write_bytes((path / "fixture.mlt").read_bytes())


def process_sample(pid):
    process = Path(f"/proc/{pid}")
    fields = (process / "stat").read_text().rsplit(")", 1)[1].split()
    rss = int((process / "statm").read_text().split()[1]) * os.sysconf("SC_PAGE_SIZE")
    return int(fields[11]) + int(fields[12]), rss, int(fields[17])


def monitor(command, directory):
    """Run a single watchdog child and sample Linux process totals."""
    log = directory / "application.log"
    samples = []
    start = time.monotonic()
    deadline = start + int(os.environ["NANOTANK_TIMELINE_TIMEOUT"])
    timed_out = False
    with log.open("wb") as output:
        child = subprocess.Popen(command, cwd=directory, stdout=output, stderr=subprocess.STDOUT)
        try:
            while child.poll() is None:
                try:
                    samples.append((time.monotonic() - start, *process_sample(child.pid)))
                except (FileNotFoundError, ProcessLookupError, IndexError):
                    pass
                if time.monotonic() >= deadline:
                    timed_out = True
                    child.send_signal(signal.SIGABRT if os.environ.get("NANOTANK_TIMELINE_ABORT")
                                      else signal.SIGTERM)
                    try:
                        child.wait(timeout=8)
                    except subprocess.TimeoutExpired:
                        child.kill()
                        child.wait()
                    break
                time.sleep(0.1)
        finally:
            if child.poll() is None:
                child.terminate()
                child.wait(timeout=5)
    rates = [
        100 * (now[1] - before[1]) / (now[0] - before[0]) / os.sysconf("SC_CLK_TCK")
        for before, now in zip(samples, samples[1:])
    ]
    report = {
        "returncode": child.returncode,
        "timed_out": timed_out,
        "pid": child.pid,
        "duration_s": time.monotonic() - start,
        "cpu_peak_percent_one_core": max(rates, default=None),
        "cpu_mean_percent_one_core": (
            100 * (samples[-1][1] - samples[0][1])
            / (samples[-1][0] - samples[0][0]) / os.sysconf("SC_CLK_TCK")
            if len(samples) > 1 else None
        ),
        "peak_rss_mib": max((row[2] / (1024 * 1024) for row in samples), default=None),
        "peak_threads": max((row[3] for row in samples), default=None),
    }
    (directory / "process.json").write_text(json.dumps(report, indent=2) + "\n")
    return bool(child.returncode)


def stats(values):
    return {"n": len(values), "median": round(statistics.median(values), 3),
            "p95": round(sorted(values)[math.ceil(len(values) * .95) - 1], 3),
            "max": round(max(values), 3)}


def summarize(events):
    result = {}
    for operation in dict.fromkeys(record["operation"] for record in events if "operation" in record):
        selected = [record for record in events if record.get("operation") == operation]
        result[operation] = {
            key: stats([record[key] for record in selected if key in record])
            for key in ("dispatch_ms", "observed_ms", "gui_gap_ms", "commit_ms")
            if any(key in record for record in selected)
        }
    return result


def launch_env(args, directory, clips, tracks, wait):
    appdata = directory / "app"
    (appdata / "runtime").mkdir(parents=True, mode=0o700)
    thumbnails = "false" if args.without_thumbnail_work else "true"
    waveforms = "false" if args.without_waveform_work else "true"
    settings = ("[player]\nprofile=\noldVideoOutput=true\npreviewHardwareDecoder=false\n"
                f"[timeline]\nthumbnails={thumbnails}\nwaveforms={waveforms}\n")
    (appdata / "shotcut.ini").write_text(settings)
    env = os.environ.copy()
    env.update(SHOTCUT_NANOTANK_APPDATA=str(appdata), SHOTCUT_WATCHDOG="1",
               XDG_CONFIG_HOME=str(appdata / "config"), XDG_DATA_HOME=str(appdata / "data"),
               XDG_CACHE_HOME=str(appdata / "cache"), XDG_STATE_HOME=str(appdata / "state"),
               QT_QPA_PLATFORM=args.platform, SDL_AUDIODRIVER="dummy",
               NANOTANK_TIMELINE_DIAGNOSTICS=str(directory),
               NANOTANK_TIMELINE_CLIPS=str(clips), NANOTANK_TIMELINE_TRACKS=str(tracks),
               NANOTANK_TIMELINE_WAIT=str(wait), NANOTANK_TIMELINE_SEED=str(args.seed),
               NANOTANK_TIMELINE_REPEATS=str(args.repeats), NANOTANK_TIMELINE_STRESS=str(args.stress),
               NANOTANK_TIMELINE_DWELL=str(args.dwell_ms),
               NANOTANK_TIMELINE_LONG=str(args.long_cuts),
               NANOTANK_TIMELINE_TIMEOUT=str(args.timeout))
    env.pop("NANOTANK_TIMELINE_ABORT", None)
    env.pop("NANOTANK_TIMELINE_VERIFY", None)
    if args.verify_timeline:
        env["NANOTANK_TIMELINE_VERIFY"] = "1"
    if args.core_on_timeout:
        env["NANOTANK_TIMELINE_ABORT"] = "1"
    env.pop("NANOTANK_TIMELINE_SNAPSHOT", None)
    env.pop("NANOTANK_TIMELINE_SAVE_CHECKPOINTS", None)
    if args.fresh_checkpoints:
        env["NANOTANK_TIMELINE_SAVE_CHECKPOINTS"] = "1"
    if args.codec_probe:
        env["LD_PRELOAD"] = str(args.codec_probe.resolve())
    if args.bundle:
        bundle = args.bundle.resolve()
        libraries = [str(bundle / "lib")]
        if args.sanitizer_lib:
            libraries.insert(0, str(args.sanitizer_lib.resolve()))
        env.update(LD_LIBRARY_PATH=os.pathsep.join(libraries), QT_PLUGIN_PATH=str(bundle / "lib/qt6"),
                   QML2_IMPORT_PATH=str(bundle / "lib/qml"), QML_IMPORT_PATH=str(bundle / "lib/qml"),
                   MLT_REPOSITORY=str(bundle / "lib/mlt-7"), MLT_DATA=str(bundle / "share/mlt-7"),
                   MLT_PROFILES_PATH=str(bundle / "share/mlt-7/profiles"),
                   FREI0R_PATH=str(bundle / "lib/frei0r-1"), LADSPA_PATH=str(bundle / "lib/ladspa"))
    if args.platform == "offscreen":
        env.update(QT_QUICK_BACKEND="software", XDG_RUNTIME_DIR=str(appdata / "runtime"))
    return env


def run(args, parser):
    if args.long_cuts:
        if not 10 <= args.long_cuts <= 200 or args.long_cuts % 10:
            parser.error("--long-cuts must be a multiple of 10 between 10 and 200")
        cases = list(itertools.product([1], [1], args.resolution, ["shared"], args.wait_ms, args.codec))
    else:
        cases = list(itertools.product(args.clips, args.tracks, args.resolution, args.sources,
                                       args.wait_ms, args.codec))
    if not args.long_cuts and any(clips < tracks or tracks < 2 for clips, tracks, *_ in cases):
        parser.error("each case needs 2 <= tracks <= clips")
    if any(cut <= 0 or cut > args.long_cuts or cut % 10 for cut in args.fresh_checkpoints):
        parser.error("fresh checkpoints must be available multiples of ten")
    if min(args.runs, args.repeats, args.dwell_ms, args.timeout) < 1:
        parser.error("runs, repeats, dwell and timeout must be positive")
    with args.executable.open("rb") as binary:
        build = hashlib.file_digest(binary, "sha256").hexdigest()
    failures = 0
    for clips, tracks, resolution, sources, wait, codec in cases:
        for index in range(args.runs):
            label = f"p{resolution}-{codec}-c{clips}-t{tracks}-{sources}-w{wait}"
            with_reports = Workspace("timeline", label)
            try:
                directory = with_reports.path
                fixture(with_reports, directory, clips, tracks, resolution, sources, codec, args.long_cuts)
                env = launch_env(args, directory, clips, tracks, wait)
                command = [str(args.executable.resolve()), "--appdata", str(directory / "app"),
                           "--noupgrade"]
                with_reports.run([sys.executable, __file__, "--monitor", str(directory), *command],
                                 env=env, timeout=args.timeout + 15)
                events_path = directory / "events.jsonl"
                events = (
                    [json.loads(line) for line in events_path.read_text().splitlines()]
                    if events_path.exists() else []
                )
                process = json.loads((directory / "process.json").read_text())
                checkpoints = {}
                if args.long_cuts:
                    for cut in range(0, args.long_cuts + 1, 10):
                        samples = [event for event in events if event.get("checkpoint") == cut]
                        checkpoints[cut] = {
                            "operations": summarize(samples),
                            "resources": next((event for event in samples if "parents" in event), {}),
                        }
                fresh = {}
                for cut in args.fresh_checkpoints:
                    snapshot = directory / f"checkpoint-{cut}.mlt"
                    if not snapshot.is_file():
                        continue
                    case_dir = directory / f"fresh-{cut}"
                    case_dir.mkdir()
                    fresh_env = launch_env(args, case_dir, cut + 1, 1, wait)
                    fresh_env["NANOTANK_TIMELINE_SNAPSHOT"] = str(snapshot)
                    fresh_command = [command[0], "--appdata", str(case_dir / "app"), "--noupgrade"]
                    with_reports.run([sys.executable, __file__, "--monitor", str(case_dir),
                                      *fresh_command], env=fresh_env, timeout=args.timeout + 15)
                    fresh_events_path = case_dir / "events.jsonl"
                    fresh_events = [json.loads(line) for line in fresh_events_path.read_text().splitlines()]
                    fresh_events_path.rename(case_dir / "events.log")
                    fresh[cut] = {
                        "passed": any(event.get("passed") for event in fresh_events),
                        "process": json.loads((case_dir / "process.json").read_text()),
                        "operations": summarize(fresh_events),
                        "resources": next((event for event in fresh_events if "parents" in event), {}),
                    }
                workload_completed = any(record.get("passed") for record in events)
                passed = workload_completed and process["returncode"] == 0
                passed = passed and len(fresh) == len(set(args.fresh_checkpoints))
                passed = passed and all(item["passed"] and item["process"]["returncode"] == 0
                                        for item in fresh.values())
                report = dict(clips=clips, tracks=tracks, resolution=resolution, sources=sources,
                              codec=codec, long_cuts=args.long_cuts, checkpoints=checkpoints, fresh=fresh,
                              wait_ms=wait, seed=args.seed, stress=args.stress, dwell_ms=args.dwell_ms,
                              run=index, sha256=build, platform=args.platform, passed=passed,
                              workload_completed=workload_completed,
                              thumbnails=not args.without_thumbnail_work,
                              waveforms=not args.without_waveform_work,
                              qt=next((event["qt"] for event in events if "qt" in event), None),
                              process=process, operations=summarize(events))
                (directory / "benchmark.json").write_text(json.dumps(report, indent=2) + "\n")
                # Keep the detailed events as a bounded Workspace diagnostic report.
                if events_path.exists():
                    events_path.rename(directory / "events.log")
                if passed:
                    with_reports.success()
                else:
                    failures += 1
                error = next((record["error"] for record in events if "error" in record), "")
                print(f"{label} run={index + 1} {'PASS' if passed else 'FAIL'} "
                      f"{with_reports.id} {error}", flush=True)
            except (OSError, ValueError, subprocess.SubprocessError) as error:
                failures += 1
                print(f"{label} FAIL {with_reports.id} {type(error).__name__}", flush=True)
            finally:
                with_reports.finish()
    return bool(failures)


def main():
    if len(sys.argv) > 3 and sys.argv[1] == "--monitor":
        return monitor(sys.argv[3:], Path(sys.argv[2]))
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--executable", type=Path, required=True, help="instrumented binary or launcher")
    parser.add_argument("--bundle", type=Path, help="portable runtime usr/bin directory")
    parser.add_argument("--codec-probe", type=Path, help="optional libavcodec allocation probe")
    parser.add_argument("--sanitizer-lib", type=Path, help="directory with the SDK sanitizer runtime")
    parser.add_argument("--clips", type=int, nargs="+", default=[10, 50, 100, 250, 500, 1000])
    parser.add_argument("--tracks", type=int, nargs="+", default=[4])
    parser.add_argument("--resolution", type=int, choices=[720, 1080, 2160], nargs="+", default=[2160])
    parser.add_argument("--sources", choices=["shared", "files", "shared-parent"], nargs="+", default=["shared"])
    parser.add_argument("--wait-ms", type=int, nargs="+", default=[0])
    parser.add_argument("--codec", choices=["h264", "h265"], nargs="+", default=["h264"])
    parser.add_argument("--long-cuts", type=int, default=0,
                        help="cut one synthetic 40-minute source at regular intervals")
    parser.add_argument("--fresh-checkpoints", type=int, nargs="+", default=[],
                        help="reopen these long-run checkpoints in fresh processes")
    parser.add_argument("--repeats", type=int, default=8)
    parser.add_argument("--runs", type=int, default=1)
    parser.add_argument("--dwell-ms", type=int, default=25)
    parser.add_argument("--seed", type=int, default=20261203)
    parser.add_argument("--stress", type=int, default=0)
    parser.add_argument("--timeout", type=int, default=240)
    parser.add_argument("--verify-timeline", action="store_true",
                        help="check delegate positions, ripple undo and indexed snapping")
    parser.add_argument("--core-on-timeout", action="store_true",
                        help="abort the isolated application on timeout for a possible core dump")
    parser.add_argument("--without-thumbnail-work", action="store_true",
                        help="disable thumbnails in this run's isolated settings")
    parser.add_argument("--without-waveform-work", action="store_true",
                        help="disable waveforms in this run's isolated settings")
    parser.add_argument("--platform", default="offscreen", choices=["offscreen", "xcb", "wayland"])
    return run(parser.parse_args(), parser)


if __name__ == "__main__":
    sys.exit(main())
