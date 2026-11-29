#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank.
# SPDX-License-Identifier: GPL-3.0-or-later
"""Generate labeled sources and measure adaptive cadence and the old pair baseline."""
import argparse
import csv
import hashlib
import json
import shutil
from pathlib import Path
import sys

import cv2 as cv
import numpy as np

from workspace import Workspace

CLI = Path(__file__).resolve().parents[1] / "prototypes/adaptive-cadence/analyze.py"


def fixture(work, name, *, frames=220, width=640, codec="ffv1", periods=(),
            quiet=(), weaken=(), small=False, busy=False, vfr=False, stop=False, blend=False,
            irregular=(), omit=(), hard_cut=True, rate="30"):
    height = width * 9 // 16
    height -= height % 2
    rng = np.random.default_rng(223)
    textures = [cv.GaussianBlur(rng.integers(20, 230, (180, 420), np.uint8), (5, 5), 0)
                for _ in range(2)]
    textures[1] = cv.addWeighted(textures[1], .55, textures[1], 0, 95)
    target = work.path / (name + ".mkv")
    phase_truth = {i for start, end, period, phases in periods
                   for i in range(start, end) if i % period in phases}
    truth = (phase_truth - set(omit)) | set(irregular)
    raw = work.path / "fixture.raw"
    with raw.open("wb") as out:
        position = 0.
        previous = None
        for i in range(frames):
            scene = int(hard_cut and len(periods) > 1 and i >= periods[1][0])
            if i in truth and i > 0:
                image = previous.copy()
                if i in weaken:
                    noise = rng.normal(0, 3.2, image.shape)
                    image = np.clip(image.astype(np.float32) + noise, 0, 255).astype(np.uint8)
            elif any(a <= i < b for a, b in quiet) and previous is not None:
                image = previous.copy()
            else:
                velocity = 2.1
                if stop:
                    velocity = 2.1 * min(1., abs((i % 21) - 10) / 5)
                position += velocity
                pos = int(position) % 420
                if small:
                    image = (textures[0][:, :320].copy() if busy else
                             np.full((180, 320), 103, np.uint8))
                    x = 16 + (int(position) % 273)
                    image[70:88, x:x+18] = textures[0][60:78, :18]
                    cv.rectangle(image, (x+1, 71), (x+10, 82), 216, 1)
                else:
                    image = np.roll(textures[scene], -pos, axis=1)[:, :320]
                if blend and i % 17 == 8:
                    following = np.roll(textures[scene], -(pos+2), axis=1)[:, :320]
                    image = cv.addWeighted(previous, .5, following, .5, 0)
            out.write(cv.resize(image, (width, height), interpolation=cv.INTER_LINEAR).tobytes())
            previous = image
    options = {
        "ffv1": ["-level", "3"],
        "libx264": ["-preset", "ultrafast", "-threads", "3", "-crf", "27"],
        "libx265": ["-preset", "ultrafast", "-x265-params", "pools=2:frame-threads=1", "-crf", "25"],
        "libsvtav1": ["-preset", "12", "-svtav1-params", "lp=2", "-crf", "29"],
    }
    filters = ["-vf", "setpts=PTS+floor(N/13)"] if vfr else []
    work.run(["ffmpeg", "-nostdin", "-v", "error", "-y", "-f", "rawvideo", "-pix_fmt", "gray",
              "-s", f"{width}x{height}", "-framerate", rate, "-i", str(raw), *filters,
              "-fps_mode", "passthrough", "-c:v", codec, *options[codec],
              "-pix_fmt", "yuv420p", str(target)], check=True, capture_output=True)
    raw.unlink()
    return target, truth


def footage_fixture(work, source):
    """Inject a known cadence into a short, independently supplied excerpt."""
    source = source.resolve(strict=True)
    video = work.run(["ffmpeg", "-v", "error", "-i", str(source), "-map", "0:v:0",
                      "-vf", "scale=640:360", "-frames:v", "300", "-an", "-pix_fmt", "yuv420p",
                      "-c:v", "rawvideo", "-threads", "1", "-fps_mode", "passthrough",
                      "-f", "rawvideo", "-"], check=True, capture_output=True).stdout
    size = 640 * 360 * 3 // 2
    frames = np.frombuffer(video, np.uint8).reshape(-1, size).copy()
    truth = set(range(7, len(frames), 11))
    rng = np.random.default_rng(675)
    for i in sorted(truth):
        frames[i] = frames[i-1]
        if i % 2:
            y = frames[i, :640*360]
            y[:] = np.clip(y.astype(np.int16) + rng.integers(-4, 5, len(y)), 0, 255)
    raw = work.path / "footage.yuv"
    raw.write_bytes(frames.tobytes())
    target = work.path / "footage.mkv"
    work.run(["ffmpeg", "-v", "error", "-f", "rawvideo", "-pixel_format", "yuv420p",
              "-video_size", "640x360", "-framerate", "24", "-i", str(raw), "-c:v",
              "libx264", "-preset", "fast", "-crf", "24", str(target)], check=True)
    raw.unlink()
    return target, truth


def baseline(work, source):
    hashes = work.run(["ffmpeg", "-v", "error", "-i", str(source), "-c:v", "rawvideo",
                       "-threads", "1", "-fps_mode", "passthrough", "-f", "framehash", "-"],
                      check=True, capture_output=True).stdout.decode()
    checksums = [line.split(",")[-1] for line in hashes.splitlines() if not line.startswith("#")]
    metrics = work.run(["ffmpeg", "-v", "error", "-filter_threads", "1", "-i", str(source),
                        "-vf", r"format=yuv444p,signalstats,metadata=mode=print:file=\-",
                        "-fps_mode", "passthrough", "-f", "null", "-"],
                       check=True, capture_output=True).stdout.decode()
    values = []
    for line in metrics.splitlines():
        if line.startswith("frame:"):
            values.append(0.)
        elif line.startswith(("lavfi.signalstats.YDIF=", "lavfi.signalstats.UDIF=", "lavfi.signalstats.VDIF=")):
            values[-1] = max(values[-1], float(line.split("=")[1]))
    assert len(checksums) == len(values) > 0
    return {i for i in range(1, len(values)) if checksums[i] == checksums[i-1] or values[i] <= .255}


def metrics(found, truth):
    tp = len(found & truth)
    precision = tp / len(found) if found else float(not truth)
    recall = tp / len(truth) if truth else 1.
    return dict(tp=tp, fp=len(found-truth), fn=len(truth-found),
                precision=round(precision, 4), recall=round(recall, 4),
                f1=round(2*precision*recall/(precision+recall), 4) if precision+recall else 0.)


def analyze(work, source, name, *options):
    report = work.path / name
    try:
        work.run([sys.executable, str(CLI), str(source), str(report), *options],
                 check=True, capture_output=True)
    except Exception as error:
        if getattr(error, "stderr", None):
            print(error.stderr.decode(), file=sys.stderr)
        raise
    with (report / "frames.csv").open() as file:
        rows = list(csv.DictReader(file))
    return report, json.loads((report / "summary.json").read_text()), rows


def integrated_fixture(work):
    worker = work.path / "worker"
    worker.mkdir()
    for source in (*CLI.parent.glob("*.py"),
                   *(CLI.parents[2] / "cleanup").glob("*.py")):
        shutil.copyfile(source, worker / source.name)
    return worker / "framerepair_worker.py"


def integrated(work, worker, source, cache, command="adaptive-inspect", *options):
    process = work.run([sys.executable, str(worker), command, "--input", str(source),
                        "--cache", str(work.path / "worker-cache"), "--adaptive-cache",
                        str(cache), *options], capture_output=True, timeout=180)
    events = [json.loads(line) for line in process.stdout.splitlines()]
    if process.returncode:
        raise AssertionError((events, process.stderr.decode()))
    assert events[-1]["progress"] == 100
    return events[-1]["result"]


def parity(worker_report, summary, rows):
    for key in ("frames", "visual", "predicted", "sections"):
        assert worker_report[key] == summary[key], key
    csv_marks = [(int(row["frame"]), float(row["timestamp"]), row["classification"])
                 for row in rows if row["classification"] in
                 {"visual", "predicted", "ambiguous", "conflict", "likely"}]
    assert [(r["frame"], r["timestamp"], r["classification"])
            for r in worker_report["marks"]] == csv_marks


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--keep-for-review", action="store_true")
    parser.add_argument("--integrated", action="store_true", help="Compare the Shotcut worker to the CLI")
    parser.add_argument("--footage", type=Path, help="Optional short excerpt for an injected-cadence benchmark")
    args = parser.parse_args()
    cv.setNumThreads(1)
    work = Workspace("adaptive-cadence", "benchmark", manual=args.keep_for_review)
    worker = integrated_fixture(work) if args.integrated else None
    cases = dict(
        arbitrary=dict(periods=[(0, 220, 13, [8])]),
        sparse=dict(frames=260, periods=[(0, 260, 25, [10])], quiet=[(85, 123)],
                    weaken=[35, 60, 160, 210], codec="libx264"),
        alternating=dict(periods=[(0, 220, 17, [3, 10])], codec="libx264"),
        consecutive=dict(periods=[(0, 220, 19, [5, 6, 7])]),
        small_object=dict(small=True, periods=[(0, 220, 11, [4])], codec="libx264"),
        busy_background=dict(small=True, busy=True, periods=[(0, 220, 11, [4])], codec="libx264"),
        natural_stop=dict(stop=True),
        still=dict(quiet=[(30, 140)]),
        camera_pan=dict(),
        variable_timing=dict(vfr=True, rate="30000/1001", periods=[(0, 220, 11, [6])]),
        switches=dict(frames=300, periods=[(0, 90, 9, [4]), (90, 171, 13, [2]),
                                         (205, 300, 11, [5])]),
        phase_switch=dict(periods=[(0, 100, 8, [2]), (100, 220, 8, [6])], hard_cut=False),
        contrary=dict(periods=[(0, 220, 13, [8])], omit=[99]),
        blend=dict(blend=True),
        isolated=dict(irregular=[19, 66, 67, 144]),
        hevc=dict(codec="libx265", periods=[(0, 220, 15, [7])]),
        av1=dict(codec="libsvtav1", periods=[(0, 220, 14, [3])]),
        uhd_4k=dict(frames=96, width=3840, codec="libx264", periods=[(0, 96, 11, [5])]),
    )
    if args.footage:
        cases["footage"] = {}
    results, failures = {}, []
    for name, options in cases.items():
        source, truth = (footage_fixture(work, args.footage) if name == "footage"
                         else fixture(work, name, **options))
        checksum = hashlib.sha256(source.read_bytes()).digest()
        report, summary, rows = analyze(work, source, name + "-report")
        visual = {int(r["frame"]) for r in rows if r["classification"] == "visual"}
        predicted = {int(r["frame"]) for r in rows if r["classification"] == "predicted"}
        old = baseline(work, source)
        if worker:
            cache = work.path / (name + "-metrics.json")
            parity(integrated(work, worker, source, cache), summary, rows)
            if name == "sparse":
                limited = integrated(work, worker, source, cache, "adaptive-inspect",
                                     "--max-period", "12")
                assert limited["reused"] and all(s["period"] <= 12 for s in limited["sections"])
            if name == "arbitrary":
                assert not integrated(work, worker, source, cache)["repair_pattern"]  # partial cycle
        results[name] = dict(truth=sorted(truth), visual=metrics(visual, truth),
                             predicted_only=metrics(predicted, truth-visual),
                             combined=metrics(visual | predicted, truth), baseline=metrics(old, truth),
                             summary=summary)
        print(name, results[name]["visual"], results[name]["combined"],
              [s["period"] for s in summary["sections"]], flush=True)
        # The independent excerpt can already contain real holds, so the
        # injected-label comparison is reported as exploratory evidence.
        if name == "footage":
            continue
        if (len(rows) != options.get("frames", 220) or not (report / "index.html").exists()
                or hashlib.sha256(source.read_bytes()).digest() != checksum):
            failures.append(f"{name}: source integrity, frame count or report")
        expected = {p for _, _, p, _ in options.get("periods", [])}
        actual = {s["period"] for s in summary["sections"]}
        if expected != actual:
            failures.append(f"{name}: expected periods {expected}, got {actual}")
        if truth and results[name]["combined"]["f1"] < .75:
            failures.append(f"{name}: combined F1 below .75")
        if not truth and visual | predicted:
            failures.append(f"{name}: false duplicates")
        for section in summary["sections"]:
            if not any(section["period"] == period and section["phases"] == phases
                       for _, _, period, phases in options.get("periods", [])):
                failures.append(f"{name}: phase mismatch")
        if name == "blend" and summary["possible_blends"] < 5:
            failures.append("Blend clues were not reported")
        if name == "variable_timing":
            native = work.run(["ffprobe", "-v", "error", "-select_streams", "v:0", "-show_frames",
                               "-show_entries", "frame=best_effort_timestamp", "-of", "json",
                               str(source)], capture_output=True, check=True)
            timestamps = [int(row["best_effort_timestamp"]) for row in json.loads(native.stdout)["frames"]]
            if timestamps != [int(row["pts"]) for row in rows] or summary["unusual_intervals"] < 10:
                failures.append("VFR timestamps were lost")
        if name == "contrary" and rows[99]["classification"] != "conflict":
            failures.append("Measured motion did not override the predicted phase")
        if name == "phase_switch" and len(summary["sections"]) != 2:
            failures.append("Phase change without a scene cut was missed")
        if name == "switches" and not any(r["candidate"] == "cut" for r in rows):
            failures.append("Scene transition missed")
        if name == "sparse":
            if not predicted or results[name]["combined"]["recall"] <= results[name]["visual"]["recall"]:
                failures.append("Adaptive search failed to recover a weak cadence slot")
            _, reused, reloaded = analyze(work, source, "reused-report", "--reuse", str(report))
            if not reused["reused"] or reloaded != rows:
                failures.append("Cache reuse changed frame observations")
        if name == "uhd_4k":
            variants = [("lk", 640), ("lk", 960), ("dis", 320), ("farneback", 320)]
            results["performance"] = [summary]
            for method, width in variants:
                _, variant, data = analyze(work, source, f"profile-{method}-{width}",
                                           "--flow", method, "--width", str(width))
                variant["accuracy"] = metrics({int(r["frame"]) for r in data
                                               if r["classification"] in {"visual", "predicted"}}, truth)
                results["performance"].append(variant)
    if worker:
        repair_cases = [("adaptive-cfr", 100, "50", 2, 1, "25"),
                        ("adaptive-arbitrary-cfr", 260, "26", 13, 8, "24")]
        results["adaptive_cfr_repair"] = []
        for name, count, input_rate, period, phase, output_rate in repair_cases:
            source, truth = fixture(work, name, frames=count, rate=input_rate,
                                    periods=[(0, count, period, [phase])])
            digest = hashlib.sha256(source.read_bytes()).hexdigest()
            cache = work.path / (name + "-metrics.json")
            output = work.path / (name + "-result.mkv")
            manifest = integrated(work, worker, source, cache, "adaptive-repair",
                                  "--output", str(output), "--expected-source-sha256", digest)
            mapping = [json.loads(line) for line in Path(str(output)+".frames.jsonl").read_text().splitlines()]
            assert manifest["output_rate"] == output_rate and len(mapping) == count - len(truth)
            assert {r["source_frame"] for r in mapping} == set(range(count)) - truth
            assert hashlib.sha256(source.read_bytes()).hexdigest() == digest
            results["adaptive_cfr_repair"].append(dict(period=period, output_rate=output_rate,
                                                       output_frames=len(mapping)))
    (work.path / "benchmark.json").write_text(json.dumps(dict(results=results, failures=failures), indent=2))
    print(work.path if args.keep_for_review or failures else work.report_path, flush=True)
    if failures:
        raise SystemExit("\n".join(failures))
    work.success()


if __name__ == "__main__":
    main()
