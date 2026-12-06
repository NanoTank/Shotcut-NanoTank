#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank.
# SPDX-License-Identifier: GPL-3.0-or-later
"""Run the Phase 1 Timeline matrix in isolated Shotcut processes."""

import argparse
from collections import Counter
from dataclasses import asdict
import hashlib
import json
from pathlib import Path
import sys

import timeline_diagnostics as diagnostics
from timeline_fixtures import MATRIX, media_bank, validate_project, write_project
from workspace import Workspace


def digest(path):
    with path.open("rb") as source:
        return hashlib.file_digest(source, "sha256").hexdigest()


def summarize_model(events):
    changes = {}
    for event in events:
        if "model" in event:
            row = changes.setdefault(event["operation"], Counter())
            row.update(event["model"])
    return {name: dict(counts) for name, counts in changes.items()}


def run_case(workspace, args, case, run):
    directory = workspace.path / f"{case.name}-{run}"
    directory.mkdir()
    project = directory / "fixture.mlt"
    write_project(case, project, "../media")
    validate_project(case, project)
    (directory / "warm.mlt").write_bytes(project.read_bytes())
    env = diagnostics.isolated_env(directory, args.platform, args.bundle,
                                   thumbnails=case.thumbnails, waveforms=case.waveforms)
    if case.proxy:
        with (directory / "app/shotcut.ini").open("a") as settings:
            settings.write("\n[proxy]\nenabled=true\n")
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
    if trace.exists():
        trace.rename(directory / "events.log")
    process_file = directory / "process.json"
    process = json.loads(process_file.read_text()) if process_file.exists() else {}
    process.pop("pid", None)
    passed = process.get("returncode") == 0 and any(event.get("passed") for event in events)
    result = {
        "case": asdict(case),
        "run": run,
        "passed": passed,
        "process": process,
        "qt": next((event["qt"] for event in events if "qt" in event), None),
        "graph": next((event for event in events if event.get("operation") == "loaded_graph"), None),
        "memory": [event for event in events if event.get("operation") == "edit_memory"],
        "operations": diagnostics.summarize(events),
        "model_signals": summarize_model(events),
        "last_started": next((event["begin"] for event in reversed(events) if "begin" in event), None),
        "error": next((event["error"] for event in events if "error" in event), None),
    }
    return result, events


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--executable", type=lambda p: Path(p).resolve(), required=True)
    parser.add_argument("--bundle", type=Path, required=True, help="directory with lib/ and share/mlt-7/")
    parser.add_argument("--cases", nargs="+", choices=MATRIX, default=list(MATRIX))
    parser.add_argument("--platform", default="offscreen", choices=("offscreen", "xcb", "wayland"))
    parser.add_argument("--size", type=int, nargs=2, default=(1280, 900), metavar=("WIDTH", "HEIGHT"))
    parser.add_argument("--runs", type=int, default=3)
    parser.add_argument("--repeats", type=int, default=5)
    parser.add_argument("--stress", type=int, default=0, help="number of additional paused edit/undo cycles")
    parser.add_argument("--dwell-ms", type=int, default=40,
                        help="post-dispatch observation window, not counted as dispatch or commit latency")
    parser.add_argument("--warmup-ms", type=int, default=750, help="settling delay after the first open")
    parser.add_argument("--timeout", type=int, default=240, help="watchdog seconds per application instance")
    parser.add_argument("--seed", type=int, default=20261206)
    args = parser.parse_args()
    if min(args.runs, args.repeats, args.dwell_ms, args.warmup_ms, args.timeout, *args.size) < 1:
        parser.error("run counts, delays, timeout and window dimensions must be positive")
    if args.stress < 0:
        parser.error("--stress cannot be negative")
    if not args.executable.is_file() or not (args.bundle / "lib/mlt-7").is_dir():
        parser.error("an instrumented executable and complete portable runtime are required")
    cases = [MATRIX[name] for name in dict.fromkeys(args.cases)]
    workspace = Workspace("timeline", "phase1-measurement")
    print(f"Timeline run {workspace.id}", flush=True)
    try:
        metadata = {
            "schema": 1,
            "executable_sha256": digest(args.executable),
            "platform": args.platform,
            "size": args.size,
            "seed": args.seed,
            "dwell_ms": args.dwell_ms,
            "warmup_ms": args.warmup_ms,
            "media": media_bank(workspace, cases),
        }
        (workspace.path / "measurement.json").write_text(json.dumps(metadata, indent=2) + "\n")
        reports = workspace.path / "cases.log"
        by_case = {case.name: [] for case in cases}
        failures = 0
        with reports.open("w") as log:
            for run in range(1, args.runs + 1):
                # Reverse alternating passes to reduce systematic order bias.
                for case in cases if run % 2 else reversed(cases):
                    result, events = run_case(workspace, args, case, run)
                    print(json.dumps(result), file=log, flush=True)
                    if result["passed"]:
                        by_case[case.name].extend(events)
                    failures += not result["passed"]
                    print(f"{case.name} {run}/{args.runs}: "
                          f"{'pass' if result['passed'] else 'FAIL'}", flush=True)
        summary = {name: {"operations": diagnostics.summarize(events),
                          "model_signals": summarize_model(events)}
                   for name, events in by_case.items()}
        (workspace.path / "summary.json").write_text(json.dumps(summary, separators=(",", ":")) + "\n")
        if not failures:
            workspace.success()
        return bool(failures)
    finally:
        workspace.finish()
        print(f"Reports for {workspace.id}: {workspace.report_path}", flush=True)


if __name__ == "__main__":
    sys.exit(main())
