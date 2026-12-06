#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank.
# SPDX-License-Identifier: GPL-3.0-or-later
"""Run the Phase 1 Timeline matrix in isolated Shotcut processes."""

import argparse
from collections import Counter
from dataclasses import asdict
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys

import timeline_diagnostics as diagnostics
from timeline_fixtures import MATRIX, media_bank, validate_project, write_project
from workspace import Workspace


def digest(path):
    with path.open("rb") as source:
        return hashlib.file_digest(source, "sha256").hexdigest()


def summarize_counts(events, key):
    changes = {}
    for event in events:
        if key in event:
            row = changes.setdefault(event["operation"], Counter())
            row.update(event[key])
    return {name: dict(counts) for name, counts in changes.items()}


def label_history(events):
    edit = None
    for event in events:
        if "target" in event:
            edit = event["target"]
        operation = event.get("operation")
        if edit and operation in ("undo", "redo"):
            yield {**event, "operation": f"{operation}_after_{edit}"}


def measure_media_decode(workspace, bundle, media):
    results = {}
    for name in media:
        timings = []
        for _ in range(3):
            probe = workspace.run(
                [str((bundle / "ffmpeg").resolve()), "-nostdin", "-nostats", "-benchmark",
                 "-threads", "4", "-i", str(workspace.path / "media" / name),
                 "-map", "0:0", "-f", "null", "-"],
                stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, text=True, timeout=60, check=True,
            )
            reading = re.search(r"bench: utime=([\d.]+)s stime=([\d.]+)s rtime=([\d.]+)s", probe.stderr)
            if not reading:
                raise ValueError(f"missing FFmpeg decode benchmark for {name}")
            user, system, elapsed = map(float, reading.groups())
            timings.append({"elapsed_ms": elapsed * 1000, "cpu_ms": (user + system) * 1000})
        results[name] = {key: diagnostics.stats([sample[key] for sample in timings])
                         for key in timings[0]}
    return results


def observe_case(workspace, directory, media, args, case, run):
    project = directory / "fixture.mlt"
    write_project(case, project, os.path.relpath(media, directory))
    validate_project(case, project)
    (directory / "warm.mlt").write_bytes(project.read_bytes())
    env = diagnostics.isolated_env(directory, args.platform, args.bundle,
                                   thumbnails=case.thumbnails, waveforms=case.waveforms,
                                   regular_graphics=args.regular_graphics)
    if case.proxy:
        with (directory / "app/shotcut.ini").open("a") as settings:
            settings.write("\n[proxy]\nenabled=true\n")
    if args.open_only:
        env["NANOTANK_TIMELINE_OPEN_ONLY"] = "1"
    if args.detach_view:
        env["NANOTANK_TIMELINE_DETACH_VIEW"] = "1"
    if args.codec_probe:
        env["LD_PRELOAD"] = str(args.codec_probe.resolve())
    if args.mlt_probe:
        env["LD_PRELOAD"] = str(args.mlt_probe.resolve())
    if args.sample_gpu:
        env["NANOTANK_TIMELINE_GPU"] = "1"
    if args.audio_drags:
        env["NANOTANK_TIMELINE_AUDIO_DRAGS"] = "1"
    if args.edit_reference:
        env["NANOTANK_TIMELINE_EDIT_REFERENCE"] = "1"
    if args.verify:
        env["NANOTANK_TIMELINE_VERIFY"] = "1"
        if case.name == "mixed-edit":
            env["NANOTANK_TIMELINE_VERIFY_CROSS_TRACK"] = "1"
    env.update(NANOTANK_TIMELINE_DIAGNOSTICS=str(directory), NANOTANK_TIMELINE_PHASE1="1",
               NANOTANK_TIMELINE_CLIPS=str(case.clips),
               NANOTANK_TIMELINE_TRACKS=str(case.audio_tracks + case.video_tracks),
               NANOTANK_TIMELINE_MIXES=str(case.video_tracks if case.transitions else 0),
               NANOTANK_TIMELINE_PROXY=str(int(case.proxy)),
               NANOTANK_TIMELINE_SEED=str(args.seed + run), NANOTANK_TIMELINE_WAIT=str(args.warmup_ms),
               NANOTANK_TIMELINE_WIDTH=str(args.size[0]), NANOTANK_TIMELINE_HEIGHT=str(args.size[1]),
               NANOTANK_TIMELINE_REPEATS=str(args.repeats), NANOTANK_TIMELINE_STRESS=str(args.stress),
               NANOTANK_TIMELINE_DWELL=str(args.dwell_ms), NANOTANK_TIMELINE_TIMEOUT=str(args.timeout))
    command = [str(args.executable), "--appdata", str(directory / "app"), "--noupgrade"]
    workspace.run([sys.executable, diagnostics.__file__, "--monitor", str(directory), *command],
                  env=env, timeout=args.timeout + 15)
    trace = directory / "events.jsonl"
    events = [json.loads(line) for line in trace.read_text().splitlines()] if trace.exists() else []
    events.extend(list(label_history(events)))
    if trace.exists():
        trace.rename(directory / "events.log")
    process_file = directory / "process.json"
    process = json.loads(process_file.read_text()) if process_file.exists() else {}
    process.pop("pid", None)
    gpu_file = directory / "gpu-samples.json"
    gpu = json.loads(gpu_file.read_text()) if gpu_file.exists() else {}
    passed = process.get("returncode") == 0 and any(event.get("passed") for event in events)
    result = {
        "case": asdict(case),
        "run": run,
        "workspace_id": workspace.id,
        "passed": passed,
        "process": process,
        "gpu": {key: diagnostics.stats([row[column] for row in gpu["samples"]])
                for column, key in enumerate(gpu.get("fields", []))
                if column and gpu["samples"]},
        "gpu_error": gpu.get("error"),
        "qt": next((event["qt"] for event in events if "qt" in event), None),
        "graph": next((event for event in events if event.get("operation") == "loaded_graph"), None),
        "memory": [event for event in events if event.get("operation") == "edit_memory"],
        "audio_drags": [event for event in events if event.get("operation") == "audio_drag"],
        "operations": diagnostics.summarize(events),
        "model_signals": summarize_counts(events, "model"),
        "layout_probe": summarize_counts(events, "layout_probe"),
        "last_started": next((event["begin"] for event in reversed(events) if "begin" in event), None),
        "error": next((event["error"] for event in events if "error" in event), None),
    }
    return result, events


def run_case(media, args, case, run):
    workspace = Workspace("timeline", f"{case.name}-{run}",
                          report_files=("events.log", "process.json", "process-samples.json", "gpu-samples.json"))
    try:
        result, events = observe_case(workspace, workspace.path, media, args, case, run)
        if result["passed"]:
            workspace.success()
        return result, events
    finally:
        workspace.finish()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--executable", type=lambda p: Path(p).resolve(), required=True)
    parser.add_argument("--baseline-executable", type=lambda p: Path(p).resolve(),
                        help="run both builds with the same media and reverse their order on alternating passes")
    parser.add_argument("--bundle", type=Path, required=True, help="directory with lib/ and share/mlt-7/")
    parser.add_argument("--cases", nargs="+", choices=MATRIX, default=list(MATRIX))
    parser.add_argument("--platform", default="offscreen", choices=("offscreen", "xcb", "wayland"))
    parser.add_argument("--size", type=int, nargs=2, default=(1280, 900), metavar=("WIDTH", "HEIGHT"))
    parser.add_argument("--runs", type=int, default=3)
    parser.add_argument("--first-run", type=int, default=1, help="first run number for resuming a matrix")
    parser.add_argument("--repeats", type=int, default=5)
    parser.add_argument("--stress", type=int, default=0, help="number of additional paused edit/undo cycles")
    parser.add_argument("--dwell-ms", type=int, default=40,
                        help="post-dispatch observation window, not counted as dispatch or commit latency")
    parser.add_argument("--warmup-ms", type=int, default=750, help="settling delay after the first open")
    parser.add_argument("--timeout", type=int, default=240, help="watchdog seconds per application instance")
    parser.add_argument("--seed", type=int, default=20261206)
    parser.add_argument("--open-only", action="store_true", help="measure just first and warm project opening")
    parser.add_argument("--detach-view", action="store_true",
                        help="detach Timeline QML in an open-only diagnostic")
    preload = parser.add_mutually_exclusive_group()
    preload.add_argument("--codec-probe", type=Path, help="optional libavcodec allocation probe (.so)")
    preload.add_argument("--mlt-probe", type=Path, help="optional synchronous MLT call probe (.so)")
    parser.add_argument("--sample-gpu", action="store_true", help="sample whole-device NVIDIA GPU and VRAM use")
    parser.add_argument("--decode-probe", action="store_true",
                        help="also measure software stream decoding with the bundled FFmpeg")
    parser.add_argument("--audio-drags", action="store_true",
                        help="exercise QML mouse drags and compare release coordinates and clip positions")
    parser.add_argument("--edit-reference", action="store_true",
                        help="measure editing and Timeline painting with playback paused")
    parser.add_argument("--regular-graphics", action="store_true",
                        help="use the default graphics backend and video output in an isolated display")
    parser.add_argument("--verify", action="store_true",
                        help="assert delegate geometry and full track restoration outside timed intervals")
    args = parser.parse_args()
    if min(args.runs, args.first_run, args.repeats, args.dwell_ms, args.warmup_ms, args.timeout, *args.size) < 1:
        parser.error("run counts, delays, timeout and window dimensions must be positive")
    if args.stress < 0:
        parser.error("--stress cannot be negative")
    if args.detach_view and not args.open_only:
        parser.error("--detach-view requires --open-only")
    if args.regular_graphics and args.platform == "offscreen":
        parser.error("--regular-graphics requires an isolated Wayland or X11 display")
    if args.audio_drags and (args.open_only or any(MATRIX[name].clips < 50 for name in args.cases)):
        parser.error("--audio-drags needs projects with at least 50 cuts and a Timeline view")
    if (not args.executable.is_file()
        or (args.baseline_executable and not args.baseline_executable.is_file())
        or not (args.bundle / "lib/mlt-7").is_dir()):
        parser.error("an instrumented executable and complete portable runtime are required")
    cases = [MATRIX[name] for name in dict.fromkeys(args.cases)]
    variants = [("candidate", args.executable)]
    if args.baseline_executable:
        variants.insert(0, ("baseline", args.baseline_executable))
    workspace = Workspace("timeline", "phase1-measurement")
    print(f"Timeline run {workspace.id}", flush=True)
    try:
        metadata = {
            "schema": 1,
            "executable_sha256": digest(args.executable),
            "baseline_sha256": digest(args.baseline_executable) if args.baseline_executable else None,
            "platform": args.platform,
            "size": args.size,
            "seed": args.seed,
            "dwell_ms": args.dwell_ms,
            "warmup_ms": args.warmup_ms,
            "open_only": args.open_only,
            "detach_view": args.detach_view,
            "codec_probe_sha256": digest(args.codec_probe) if args.codec_probe else None,
            "mlt_probe_sha256": digest(args.mlt_probe) if args.mlt_probe else None,
            "sample_gpu": args.sample_gpu,
            "audio_drags": args.audio_drags,
            "edit_reference": args.edit_reference,
            "regular_graphics": args.regular_graphics,
            "verify": args.verify,
            "media": media_bank(workspace, cases),
        }
        (workspace.path / "measurement.json").write_text(json.dumps(metadata, indent=2) + "\n")
        reports = workspace.path / "cases.log"
        by_variant = {variant: {case.name: [] for case in cases} for variant, _ in variants}
        failures = 0
        with reports.open("w") as log:
            for run in range(args.first_run, args.first_run + args.runs):
                # Reverse alternating passes to reduce systematic order bias.
                for case in cases if run % 2 else reversed(cases):
                    for variant, binary in variants if run % 2 else reversed(variants):
                        configuration = argparse.Namespace(**vars(args))
                        configuration.executable = binary
                        result, events = run_case(workspace.path / "media", configuration, case, run)
                        print(json.dumps({"variant": variant, **result}), file=log, flush=True)
                        completed = run - args.first_run + 1
                        if result["passed"]:
                            by_variant[variant][case.name].extend(events)
                        failures += not result["passed"]
                        print(f"{variant} {case.name} {completed}/{args.runs}: "
                              f"{'pass' if result['passed'] else 'FAIL'}", flush=True)
        summary = {
            variant: {
                name: {"operations": diagnostics.summarize(events),
                       "model_signals": summarize_counts(events, "model"),
                       "layout_probe": summarize_counts(events, "layout_probe")}
                for name, events in by_case.items()
            }
            for variant, by_case in by_variant.items()
        }
        if not args.baseline_executable:
            summary = summary["candidate"]
        (workspace.path / "summary.json").write_text(json.dumps(summary, separators=(",", ":")) + "\n")
        if args.decode_probe:
            decode = measure_media_decode(workspace, args.bundle, metadata["media"])
            (workspace.path / "decode.json").write_text(json.dumps(decode, indent=2) + "\n")
        if not failures:
            workspace.success()
        return bool(failures)
    finally:
        workspace.finish()
        print(f"Reports for {workspace.id}: {workspace.report_path}", flush=True)


if __name__ == "__main__":
    sys.exit(main())
