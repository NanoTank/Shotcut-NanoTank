# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Synthetic native-PTS accuracy, abstention and bounded-decode benchmarks."""
import argparse
from fractions import Fraction as F
import json
from pathlib import Path
import signal
from statistics import median
import subprocess
import sys
import time

from workspace import ROOT, Workspace

sys.path[:0] = [str(ROOT/"extensions/prototypes/adaptive-cadence-phase3"),
                str(ROOT/"extensions/tests/cadence_phase1"),
                str(ROOT/"extensions/tests/cadence_hypotheses")]
from fixtures import CLOCK, COUNT, H, W, mapping, timestamps
from media import FFMPEG, expression, require, run, sha256, write_json
from quick_analysis import FORMAT, analyze
from quick_decode import MediaError


CLI = ROOT/"extensions/prototypes/adaptive-cadence-phase3/quick_analysis.py"
ENCODERS = {
    "h264": ("libx264", "-preset", "ultrafast", "-crf", "21", "-sc_threshold", "0", "-bf", "2"),
    "hevc": ("libx265", "-preset", "ultrafast", "-crf", "21", "-x265-params", "pools=4:frame-threads=2:scenecut=0"),
    "av1": ("libsvtav1", "-preset", "12", "-crf", "28", "-svtav1-params", "lp=4"),
}
# Codec, raster, input/output clocks, duration, keyframe interval, expected family/period.
CFR = {
    "4k-h264-short": ("h264", "3840x2160", F(30), F(60), 12, 60, ("integer", F(2))),
    "4k-h264-long": ("h264", "3840x2160", F(30), F(60), 48, 180, ("integer", F(2))),
    "4k-hevc": ("hevc", "3840x2160", F(30), F(60), 12, 120, ("integer", F(2))),
    "1080-av1": ("av1", "1920x1080", F(30), F(60), 12, 120, ("integer", F(2))),
    "25-to-30": ("h264", "1920x1080", F(25), F(30), 20, 45, ("integer", F(6))),
    "25-to-ntsc": ("h264", "1920x1080", F(25), F(30000, 1001), 32, 90, ("fractional", F(1200, 199))),
    "intact": ("h264", "1920x1080", F(30), F(30), 12, 90, None),
    "static": ("hevc", "1920x1080", F(30), F(60), 12, 120, None),
}
SCHEDULED = {
    "motif-5-6": ("P02", ("pattern", F(11))),
    "phase-switch": ("P04", ("integer", F(7))),
    "cadence-switch": ("P10", ("integer", F(8))),
    "natural-holds": ("P07", None),
    "vfr-time": ("P05", ("time", F(27, 100))),
    "vfr-intact": ("P08", None),
}


def encode_cfr(work, name, args):
    codec, size, base, rate, duration, gop, _ = args
    path = work.path/f"{name}.mp4"
    frames = int(duration*rate)
    source = f"testsrc2=s={size}:r={base}"
    if name == "static":
        source = f"color=c=gray:s={size}:r={base}"
    run(work, [*FFMPEG, "-loglevel", "error", "-f", "lavfi", "-i", source,
               "-vf", f"fps={rate}:start_time=0:round=up", "-frames:v", str(frames), "-c:v",
               *ENCODERS[codec], "-threads", "6", "-g", str(gop), "-pix_fmt", "yuv420p",
               "-video_track_timescale", "120000", str(path)])
    # ceil(input_pts / output_interval) maps each output slot to floor(index * base / rate).
    pts = {F(i)/rate for i in range(1, frames) if int(i*base/rate) == int((i-1)*base/rate)}
    return path, pts, frames


def encode_schedule(work, name, case):
    path = work.path/f"{name}.mp4"
    pts = timestamps(case)
    states, labels = mapping(case, pts)
    if name == "motif-5-6":
        selected = {i for i in range(1, COUNT) if i % 11 in (3, 8) and i != 349}
        states = [i-1 if i in selected else i for i in range(COUNT)]
    else:
        selected = {i for i, label in enumerate(labels) if label["artificial_duplicate"]}
    # Exercise nonzero stream start as well as native VFR PTS and B-frame seek.
    start = 2*CLOCK if name == "vfr-time" else 0
    pts = [t+start for t in pts]
    schedule, graph = (work.path/f"{name}.{suffix}" for suffix in ("mapping", "filter"))
    schedule.write_text(json.dumps(states))
    graph.write_text(f"scale=1920:1080:flags=bicubic,settb=1/{CLOCK},setpts={expression(pts)}")
    render = ROOT/"extensions/tests/cadence_hypotheses/fixtures.py"
    run(work, [sys.executable, "-B", str(render), case, str(schedule), *FFMPEG, "-loglevel", "error",
               "-f", "rawvideo", "-pixel_format", "yuv420p", "-video_size", f"{W}x{H}", "-framerate", "30",
               "-i", "pipe:0", "-filter_script:v", str(graph), "-c:v", "libx264", "-preset", "veryfast",
               "-crf", "16", "-g", "100", "-keyint_min", "100", "-sc_threshold", "0", "-bf", "3",
               "-threads", "4", "-fps_mode", "passthrough", "-enc_time_base:v", f"1:{CLOCK}",
               "-video_track_timescale", str(CLOCK), str(path)])
    return path, {F(pts[i], CLOCK) for i in selected}, len(pts)


def summary(result, oracle, frame_count):
    tested = (result["hypotheses"][-1].get("audit", []) if result["cadence"] else [])
    positives = {F(t) for row in tested for t in row["confirmed_pts"]}
    expected = {t for t in oracle if any(F(s["first_pts"]) < t < F(s["last_pts"])
                for s in result["samples"] if s["first_pts"] is not None
                and s["sample"] in {row["sample"] for row in tested})}
    return dict(decision=result["decision"], cadence=result["cadence"], hypotheses=result["hypotheses"],
                **result["processing"], source_frames=frame_count, samples=result["samples"],
                audit_true=len(positives & expected),
                audit_false=len(positives-expected), audit_missed=len(expected-positives),
                audit_pts=sorted(map(str, positives)))


def evaluate(result, expected, name):
    if expected is None:
        require(result["cadence"] is None, f"{name}: ambiguous or intact media received a cadence")
        return
    require(result["cadence"] is not None, f"{name}: cadence was not supported ({result['decision']})")
    models = result["cadence"]["models"]
    family, period = expected
    require(models[0]["family"] == family and abs(F(models[0]["period"])-period) < F(1, 200),
            f"{name}: incorrect cadence family or period")
    if name in ("cadence-switch", "phase-switch"):
        expected_second = "6" if name == "cadence-switch" else "7"
        require(len(models) == 2 and models[1]["period"] == expected_second,
                f"{name}: local change was not detected")
        if name == "phase-switch":
            require(models[0]["phase"] != models[1]["phase"], f"{name}: missing phase change")
    require(result["audit_false"] == 0 and result["audit_true"] >= 6,
            f"{name}: sampled audit disagrees with the independent oracle")


def contract(work, source, expected):
    report = work.path/"quick-contract.json"
    cli = [sys.executable, "-B", str(CLI), str(source)]
    started = time.monotonic()
    complete = work.run([*cli, "--period", "2", "--report", str(report)], capture_output=True, timeout=60)
    elapsed = round(time.monotonic()-started, 3)
    require(complete.returncode == 0, "Manual CLI command failed")
    result = json.loads(report.read_bytes())
    require(result["format"] == FORMAT and result["verification"]["required"] and
            not result["verification"]["automatic"] and result["requested_gaps"] == [2] and
            result["estimated_original_rate"] == "30" and result["estimated_repeated_fraction"] == "1/2",
            "Manual quick diagnosis did not preserve the stage/rate contract")
    require(result["processing"]["sample_count"] == expected["sample_count"], "Manual mode read extra samples")
    events = [json.loads(line) for line in complete.stderr.splitlines()]
    counters = ("decoded_frames", "evaluated_frames", "preroll_frames", "samples_completed")
    require(all(event["percent"] is None and event["samples_completed"] <= event["samples_planned"] for event in events)
            and all(a[key] <= b[key] for a, b in zip(events, events[1:]) for key in counters)
            and events[-1]["phase"] == "finished" and all(events[-1][k] == result["processing"][k] for k in counters[:3]),
            "Progress does not reflect measured work")
    unchanged = report.read_bytes()
    second = work.run([*cli, "--report", str(report)], capture_output=True, timeout=10)
    require(second.returncode == 2 and report.read_bytes() == unchanged, "Existing report was overwritten")

    # The distinct report schema must be refused by the full plan entry point before reading the media.
    full = CLI.with_name("analyze_cadence.py")
    rejected = work.run([sys.executable, "-B", str(full), "plan", str(source), "--analysis", str(report),
                        "--output", str(work.path/"quick-plan.json")], capture_output=True, timeout=10)
    require(rejected.returncode == 2 and not (work.path/"quick-plan.json").exists(),
            "A quick report produced a repair plan")
    return elapsed


def cancellation(work, source):
    report = work.path/"interrupted.json"
    cli = [sys.executable, "-B", str(CLI), str(source), "--report", str(report), "--threads", "1"]
    with subprocess.Popen(cli, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE) as command:
        try:
            children = Path(f"/proc/{command.pid}/task/{command.pid}/children")
            deadline = time.monotonic()+10
            killed = None
            while time.monotonic() < deadline and command.poll() is None:
                for child in children.read_text().split():
                    try:
                        if Path(f"/proc/{child}/comm").read_text().strip() == "ffmpeg":
                            killed = child
                            break
                    except FileNotFoundError:
                        continue
                if killed:
                    break
                time.sleep(.005)
            require(killed is not None, "Failed to observe the live FFmpeg decoder")
            started = time.monotonic()
            command.send_signal(signal.SIGTERM)
            _, events = command.communicate(timeout=3)
            require(command.returncode == 130 and b'"cancelled"' in events and not report.exists() and
                    not Path(f"/proc/{killed}").exists(), "Cancellation leaked a decoder or a report")
            return round(time.monotonic()-started, 3)
        finally:
            if command.poll() is None:
                command.terminate()
                command.communicate(timeout=3)


def compare(source, oracle, frame_count, hardware):
    variants = [(n, 320, False, ()) for n in (1, 2, 4, 8)]
    variants += [(4, w, False, ()) for w in (240, 480)] + [(4, 320, False, (2,))]
    if hardware:
        variants.append((4, 320, True, ()))
    table = []
    for threads, width, gpu, manual in variants:
        try:
            repeats = [summary(analyze(source, threads=threads, width=width, hardware=gpu, manual=manual), oracle, frame_count)
                       for _ in range(3)]
        except MediaError:
            if not gpu:
                raise
            table.append(dict(threads=threads, width=width, cuda=True, decision="decoder_unavailable"))
            continue
        signatures = {(r["decision"], json.dumps(r["cadence"], sort_keys=True), tuple(r["audit_pts"])) for r in repeats}
        require(len(signatures) == 1, "Repeated evaluation of the same sample schedule was inconsistent")
        row = dict(repeats[0], manual=list(manual), timing_samples=[r["total_seconds"] for r in repeats],
                   median_seconds=median(r["total_seconds"] for r in repeats))
        table.append(row)
    return table


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--case", action="append", choices=tuple(CFR)+tuple(SCHEDULED))
    parser.add_argument("--compare", action="store_true", help="Measure CPU threads and dimensions on the first 4K case")
    parser.add_argument("--compare-cuda", action="store_true", help="Include an RTX/CUDA candidate in the comparison")
    args = parser.parse_args()
    work = Workspace("adaptive-cadence", "phase31-benchmark")
    selected = args.case or tuple(CFR)+tuple(SCHEDULED)
    report = dict(cases={})
    output = work.path/"quick-results.json"
    for name in selected:
        print(f"Measure {name}", flush=True)
        if name in CFR:
            data = CFR[name]
            source, oracle, frame_count = encode_cfr(work, name, data)
            expected = data[-1]
        else:
            case, expected = SCHEDULED[name]
            source, oracle, frame_count = encode_schedule(work, name, case)
        source_hash = sha256(source)
        result = summary(analyze(source), oracle, frame_count)
        report["cases"][name] = {k: v for k, v in result.items() if k != "hypotheses"}
        write_json(work.path/f"{name}-details.json", result)
        write_json(output, report)
        print(name, result["decision"], f"{result['total_seconds']:.3f}s",
              f"{result['decoded_frames']}/{frame_count} decoded, {result['audit_false']} false audit hits", flush=True)
        evaluate(result, expected, name)
        intervals = sorted((F(s["first_pts"]), F(s["last_pts"])) for s in result["samples"] if s["first_pts"])
        require(all(a[1] < b[0] for a, b in zip(intervals, intervals[1:])), f"{name}: samples overlap")
        if name == "4k-h264-short" and result["cadence"]:
            report["manual_cli_seconds"] = contract(work, source, result)
            report["cancellation_seconds"] = cancellation(work, source)
            wrong = summary(analyze(source, manual=(6,)), oracle, frame_count)
            require(wrong["hypotheses"][0]["decision"] == "all_requested_phases_contradicted" and
                    wrong["cadence"]["models"][0]["period"] == "2", "Manual contradiction bypassed review")
            manual = summary(analyze(source, manual=(2,)), oracle, frame_count)
            report["manual_period_2"] = manual
        if name == "25-to-30":
            report["manual_period_6"] = summary(analyze(source, manual=(6,)), oracle, frame_count)
            evaluate(report["manual_period_6"], expected, name)
        if name == "motif-5-6" and result["cadence"]:
            report["manual_motif"] = summary(analyze(source, manual=(5, 6)), oracle, frame_count)
            evaluate(report["manual_motif"], expected, name)
        if name == "4k-h264-short" and (args.compare or args.compare_cuda):
            report["comparison"] = compare(source, oracle, frame_count, args.compare_cuda)
        require(sha256(source) == source_hash, f"{name}: source bytes changed")
        allocation = source.stat()
        require(allocation.st_nlink == 1, f"{name}: generated source has another filesystem link")
        source.unlink()
        report["cases"][name]["generated_source_bytes_reclaimed"] = allocation.st_blocks*512
        write_json(output, report)
    if {"4k-h264-short", "4k-h264-long"} <= report["cases"].keys():
        short, long = (report["cases"][key] for key in ("4k-h264-short", "4k-h264-long"))
        require(short["evaluated_frames"] == long["evaluated_frames"] and short["sample_count"] == long["sample_count"],
                "Sample work unexpectedly grew with clip length")
    work.success()
    print(f"Report test-work/reports/{work.id}", flush=True)


if __name__ == "__main__":
    main()
