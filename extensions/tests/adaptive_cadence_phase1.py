#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Run the Phase 1 cadence benchmark or evaluate a media-only repair result."""
import argparse
import csv
from fractions import Fraction
import json
from pathlib import Path
import sys
import time

from workspace import ROOT, Workspace

sys.path.insert(0, str(Path(__file__).with_name("cadence_phase1")))
from corpus import CASES, VARIANTS, build, held_key
from measure import measure
from media import NTSC, convert, require, resources, run, sha256, video_info, write_json
from scene import CLOCK, CUES, state

PROTOTYPE = "6c87622682279c46b52177b99e1fc32ea96ce1cf"
METHODS = ("input", "fps", "mpdecimate", "adaptive", "worker")


def detections(found, truth):
    found = set(found)
    require(all(type(i) is int and 0 < i < len(truth["frames"]) for i in found),
            "Detections must be nonzero input frame indices")
    expected = {f["index"] for f in truth["frames"] if f["artificial_duplicate"]}
    natural = {f["index"] for f in truth["frames"] if f["natural_repetition"]}
    correct = found & expected
    return dict(tp=len(correct), fn=len(expected-found), fp=len(found-expected),
                fp_natural=len(found & natural), fp_other=len(found-expected-natural),
                precision=len(correct)/len(found) if found else None,
                recall=len(correct)/len(expected) if expected else None,
                true_indices=sorted(correct), missed_indices=sorted(expected-found),
                natural_false_indices=sorted(found & natural),
                other_false_indices=sorted(found-expected-natural))


def remaining(mapping, pts, truth):
    origins = [truth["frames"][i]["original_index"] for i in mapping]
    originals = truth["originals"]
    artificial, natural = [], []
    for i in range(1, len(origins)):
        a, b = originals[origins[i-1]], originals[origins[i]]
        ideal_a, ideal_b = state(pts[i-1]*CLOCK), state(pts[i]*CLOCK)
        held = held_key(a["pose"])
        if held is not None and held == held_key(b["pose"]) == held_key(ideal_a) == held_key(ideal_b):
            natural.append(i)
        elif origins[i-1] == origins[i]:
            artificial.append(i)
    return dict(artificial_repetition_indices=artificial, natural_repetition_indices=natural,
                output_to_input=mapping, omitted_original_indices=sorted(
                    set(range(len(originals))) - set(origins)))


def pinned_prototype(work, python):
    check = work.run([python, "-B", "-c", "import cv2, numpy"], capture_output=True, timeout=30)
    require(check.returncode == 0, "Use --baseline-python with an existing local OpenCV/NumPy environment")
    base = work.path / "prototype"
    base.mkdir()
    for name in ("analyze.py", "cadence.py", "review.py"):
        (base / name).write_bytes(run(work, ["git", "show",
            f"{PROTOTYPE}:extensions/prototypes/adaptive-cadence/{name}"]))
    revision = run(work, ["git", "rev-parse", PROTOTYPE]).decode().strip()
    version = run(work, [python, "-B", "-c", "import cv2; print(cv2.__version__)"]).decode().strip()
    return base / "analyze.py", revision, version


def adaptive(work, prototype, python, source, directory, source_info, truth):
    timing = directory / "adaptive.time"
    out = directory / "adaptive"
    run(work, [python, "-B", str(prototype), str(source), str(out)], timing=timing)
    with (out / "frames.csv").open(newline="", encoding="utf-8") as file:
        rows = list(csv.DictReader(file))
    base = Fraction(source_info[0]["time_base"])
    require([int(r["pts"])*base for r in rows] == source_info[1],
            "Adaptive baseline PTS differ from ffprobe")
    visual = {int(r["frame"]) for r in rows if r["classification"] == "visual"}
    predicted = {int(r["frame"]) for r in rows if r["classification"] == "predicted"}
    summary = json.loads((out / "summary.json").read_text())
    for name in ("metrics", "summary"):
        (out / f"{name}.json").rename(out / f"{name}.scratch")
    summary.update(performance=resources(timing), visual_score=detections(visual, truth),
                   predicted_score=detections(predicted, truth),
                   combined_score=detections(visual | predicted, truth),
                   cut_indices=[int(r["frame"]) for r in rows if r["cut"] == "True"],
                   repair_output=False)
    return summary


def worker_event(work, source, cache, command, timing, output=None):
    cli = ROOT / "extensions/cleanup/framerepair_worker.py"
    args = [sys.executable, "-B", str(cli), command, "--input", str(source), "--cache", str(cache)]
    if output is not None:
        args += ["--output", str(output)]
    events = run(work, args, timing=timing).decode().splitlines()
    result = json.loads(events[-1])["result"]
    result.pop("source", None)
    return result


def worker(work, source, directory, truth):
    cache = directory / "worker"
    timing = directory / "worker.time"
    analysis = worker_event(work, source, cache, "analyze", timing)
    exact = {r["frame"] for r in analysis["marked_ranges"] if r["exact"]}
    near = {r["frame"] for r in analysis["marked_ranges"] if r["near"]}
    result = dict(eligible=analysis["eligible"], problems=analysis["problems"],
                  timing_anomalies=len(analysis["anomalous_timestamps"]), pattern=analysis["pattern"],
                  raw_exact_score=detections(exact, truth), raw_plus_near_score=detections(exact|near, truth),
                  cut_indices=analysis["scene_changes"], performance=resources(timing), repair_output=False)
    output = None
    if analysis["eligible"]:
        output = directory / "worker-result.mkv"
        worker_event(work, source, cache, "repair", timing, output)
        result.update(repair_output=True, repair_performance=resources(timing))
    # Keep path-bearing internals in the temporary workspace instead of its report archive.
    for file in cache.rglob("*.json"):
        file.rename(file.with_suffix(".scratch"))
    return result, output


def summary_measurement(result):
    timing = result["timing"]
    shape = result["geometry"]
    sync = result["sync"]
    return dict(frames=timing["frames"], interval_counts=timing["distinct_intervals_s"],
                missing_grid=len(timing["missing_grid_pts_s"]), extra_grid=len(timing["extra_grid_pts_s"]),
                video_duration_error_ms=timing["video_duration_error_ms"],
                container_error_ms=timing["container_error_ms"],
                audio_duration_error_ms=timing["audio_duration_error_ms"],
                end_av_delta_ms=timing["end_av_delta_ms"], audio=result["audio"],
                cut_mismatches=len(shape["cut_or_scene_mismatch_frames"]),
                missing_objects=len(shape["untracked"]), jumps=shape["jump_transitions"],
                position_error_px=shape["position_error_px"], displacement_residual_px=shape["displacement_residual_px"],
                position_error_by_object_px=shape["position_error_by_object_px"],
                pixel_error=result["pixel_error"], sync=sync)


def summary_detection(result):
    return {key: result[key] for key in ("tp", "fn", "fp", "fp_natural", "fp_other", "precision", "recall")}


def save_measurement(directory, stem, result):
    slim = summary_measurement(result)
    write_json(directory / f"{stem}.json", result)
    return slim


def verify_oracle(truth, entry, info):
    case = truth["case"]
    pts = [Fraction(frame["pts"], CLOCK) for frame in truth["frames"]]
    require(pts == info[1], f"{case}: corpus timestamp mismatch")
    positives = sum(f["artificial_duplicate"] for f in truth["frames"])
    require(bool(positives) == bool(CASES[case][1]), f"{case}: missing positive/negative control")
    require(any(f["natural_repetition"] for f in truth["frames"]), f"{case}: missing natural holds")
    require(sum(f["scene_change"] for f in truth["frames"]) == 3, f"{case}: missing hard cuts")
    if not CASES[case][1]:
        require(Fraction(truth["expected_video_end"], CLOCK) == Fraction(
                entry["variants"]["lossless"]["timing"]["video_end"]),
                f"{case}: unexpected clean lossless duration")
    return positives


def bench(work, corpus, manifest, cases, variants, methods, python):
    summary = dict(schema=1, ffmpeg=run(work, ["ffmpeg", "-version"]).decode().splitlines()[0],
                   fixture_ffmpeg=manifest["ffmpeg"], cases={})
    if "adaptive" in methods:
        prototype, revision, version = pinned_prototype(work, python)
        summary.update(adaptive_revision=revision, opencv=version)
    media = corpus / "media"
    for case in cases:
        entry = manifest["cases"][case]
        truth = json.loads((corpus / "truth" / entry["truth"]).read_text())
        require(truth["case"] == case and truth["clock"] == CLOCK,
                f"{case}: truth file does not match the manifest")
        result = summary["cases"][case] = {}
        native_ref, target_ref = (media / entry[key] for key in ("native_reference", "target_reference"))
        native_info, target_info = (video_info(work, path) for path in (native_ref, target_ref))
        for variant in variants:
            start = time.monotonic()
            print(f"Measure {case} {variant}", flush=True)
            directory = work.path / f"{case}-{variant}"
            directory.mkdir()
            asset = entry["variants"][variant]
            source = media / asset["file"]
            require(sha256(source) == asset["sha256"], f"{case}/{variant}: corpus checksum mismatch")
            info = video_info(work, source)
            positives = verify_oracle(truth, entry, info)
            item = result[variant] = dict(truth_artificial=positives, truth_natural=sum(
                f["natural_repetition"] for f in truth["frames"]), original_frames=len(truth["originals"]),
                truth_omitted=len(truth["omitted_original_ids"]), input_file_bytes=asset["bytes"])
            if "input" in methods:
                score = measure(work, source, native_ref, directory, info, native_info)
                item["input"] = save_measurement(directory, "input", score)
                require(len(score["sync"]["markers"]) == len(CUES) and
                        not score["sync"]["missing_audio"] and not score["sync"]["missing_optical"],
                        f"{case}/{variant}: expected audio/visual cues are missing")
                if variant == "lossless" and case in {"T01", "T04", "T07"}:
                    require(score["pixel_error"]["identical"] and not score["geometry"]["untracked"]
                            and not score["geometry"]["jump_transitions"]
                            and score["geometry"]["position_error_px"]["p95"] < 3
                            and score["sync"]["local_abs_residual_ms"]["max"] < 1,
                            f"{case}: clean lossless reference control failed")
            for method in ("fps", "mpdecimate"):
                if method not in methods:
                    continue
                output = directory / f"{method}.nut"
                output_info, mapping, dropped, perf = convert(work, source, output,
                    decimate=method == "mpdecimate", source_info=info)
                score = measure(work, output, target_ref, directory, output_info, target_info)
                residual = remaining(mapping, output_info[1], truth)
                score["selection"] = residual
                score["performance"] = perf
                if method == "mpdecimate":
                    score["detection"] = detections(dropped, truth)
                item[method] = save_measurement(directory, method, score)
                item[method].update(performance=perf, remaining_artificial=len(
                    residual["artificial_repetition_indices"]), remaining_natural=len(
                    residual["natural_repetition_indices"]), omitted_originals=len(
                    residual["omitted_original_indices"]))
                if method == "mpdecimate":
                    item[method]["detection"] = summary_detection(score["detection"])
            if "adaptive" in methods:
                score = adaptive(work, prototype, python, source, directory, info, truth)
                write_json(directory / "adaptive-scores.json", score)
                item["adaptive"] = {key: value for key, value in score.items() if not key.endswith("_score")}
                item["adaptive"].update({key: summary_detection(score[key]) for key in
                                        ("visual_score", "predicted_score", "combined_score")})
            if "worker" in methods:
                score, output = worker(work, source, directory, truth)
                write_json(directory / "worker-scores.json", score)
                item["worker"] = {key: summary_detection(value) if key.endswith("_score") else value
                                  for key, value in score.items()}
                if output is not None:
                    item["worker"]["repair"] = save_measurement(directory, "worker-repair",
                        measure(work, output, target_ref, directory, ref_info=target_info))
            item["benchmark_wall_s"] = round(time.monotonic()-start, 3)
            write_json(work.path / "00-results.json", summary)
    return summary


def evaluate(work, corpus, manifest, args):
    case, variant = args.case[0], args.variant[0]
    entry = manifest["cases"][case]
    truth = json.loads((corpus / "truth" / entry["truth"]).read_text())
    report = dict(case=case, variant=variant)
    if args.detections:
        indices = json.loads(args.detections.read_text())
        require(isinstance(indices, list), "Detections must be a JSON list")
        report["detection"] = detections(indices, truth)
    if args.candidate:
        reference = corpus / "media" / entry["target_reference"]
        report["repair"] = measure(work, args.candidate.resolve(strict=True), reference, work.path)
    if args.performance:
        report["performance"] = resources(args.performance)
    write_json(work.path / "00-candidate.json", report)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--corpus", type=Path, help="Reuse a generated fixture directory")
    parser.add_argument("--case", action="append", choices=CASES)
    parser.add_argument("--variant", action="append", choices=VARIANTS)
    parser.add_argument("--method", action="append", choices=METHODS)
    parser.add_argument("--baseline-python", default=sys.executable,
                        help="Existing local Python environment with OpenCV and NumPy")
    parser.add_argument("--candidate", type=Path, help="Measure the actual output of an external repair")
    parser.add_argument("--detections", type=Path, help="Score an external JSON list of input frame indices")
    parser.add_argument("--performance", type=Path, help="Optional GNU time '%%e %%U %%S %%M' file for a CPU candidate")
    args = parser.parse_args()
    external = args.candidate or args.detections
    if external and (len(args.case or []) != 1 or len(args.variant or []) != 1 or not args.corpus):
        parser.error("External evaluation requires --corpus and exactly one --case and --variant")
    if args.performance and not args.candidate:
        parser.error("--performance requires --candidate")
    work = Workspace("adaptive-cadence", "phase1")
    cases = tuple(dict.fromkeys(args.case or CASES))
    root = args.corpus.resolve(strict=True) if args.corpus else work.path / "corpus"
    manifest = json.loads((root / "manifest.json").read_text()) if args.corpus else build(work, root, cases)
    if external:
        evaluate(work, root, manifest, args)
    else:
        bench(work, root, manifest, cases, tuple(dict.fromkeys(args.variant or VARIANTS)),
              args.method or METHODS,
              args.baseline_python)
    work.success()
    print(f"Report test-work/reports/{work.id}", flush=True)


if __name__ == "__main__":
    main()
