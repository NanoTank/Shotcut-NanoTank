#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Validate the media-only Phase 2 cadence detector and interpolation plan."""
import argparse
from collections import Counter
import csv
from fractions import Fraction
import json
import math
from pathlib import Path
from statistics import median, quantiles
import sys

from workspace import ROOT, Workspace

sys.path.insert(0, str(Path(__file__).with_name("cadence_phase2")))
from holdout import make as make_holdout, RECIPES
from adaptive_cadence_phase1 import pinned_prototype
from media import convert, require, resources, run, video_info, write_json

ANALYZER = ROOT / "extensions/prototypes/adaptive-cadence-phase2/analyze.py"
CASES = tuple(f"T{i:02}" for i in range(1,9))
VARIANTS = ("lossless", "high", "low")
PHASE1_BASELINE = "992d2a2b798688f35c28d333b61cf5fc65528610"


def detection(found, expected, natural=frozenset(), scene=frozenset()):
    found, expected = set(found), set(expected)
    correct = found & expected
    wrong = found - expected
    precision = len(correct)/len(found) if found else None
    recall = len(correct)/len(expected) if expected else None
    return dict(tp=len(correct), fp=len(wrong), fn=len(expected-correct), precision=precision,
                recall=recall, f1=2*len(correct)/(len(found)+len(expected))
                if found or expected else None, fp_natural=len(wrong & natural),
                fp_intact=len(wrong - natural - scene), fp_cut=len(wrong & scene),
                false_indices=sorted(wrong), missed_indices=sorted(expected-correct))


def objects(frame):
    return frame["ideal_pose"]["objects"]


def displacement(a, b):
    return max((math.dist(a[key], b[key]) for key in a.keys() & b.keys()), default=0.)


def labels(truth):
    frames, originals = truth["frames"], truth["originals"]
    artificial = {f["index"] for f in frames if f["artificial_duplicate"]}
    natural = {f["index"] for f in frames if f["natural_repetition"]}
    cuts = {f["index"] for f in frames if f["scene_change"]}
    # Independent visibility proxy: analytical displacement at the output
    # times, not a threshold on the detector's confidence or scores.
    unobservable = {i for i in artificial if i in cuts or (
        frames[i]["ideal_pose"]["scene"] == frames[i-1]["ideal_pose"]["scene"]
        and displacement(objects(frames[i]), objects(frames[i-1])) < 4.)}
    omissions, jumps, step_excursions = set(), set(), set()
    for i, (a, b) in enumerate(zip(frames, frames[1:]), 1):
        if i in cuts:
            continue
        if b["original_index"]-a["original_index"]>1:
            omissions.add(i)
        if a["ideal_pose"]["scene"] != b["ideal_pose"]["scene"]:
            continue
        earlier, later = (originals[f["original_index"]]["pose"]["objects"] for f in (a,b))
        residuals = [math.hypot((later[k][0]-earlier[k][0])-(objects(b)[k][0]-objects(a)[k][0]),
                                (later[k][1]-earlier[k][1])-(objects(b)[k][1]-objects(a)[k][1]))
                     for k in earlier.keys() & later.keys() & objects(a).keys() & objects(b).keys()]
        if any(value>3 for value in residuals):
            jumps.add(i)
        if any(math.dist(later[k],earlier[k])-math.dist(objects(b)[k],objects(a)[k])>3
               for k in earlier.keys() & later.keys() & objects(a).keys() & objects(b).keys()):
            step_excursions.add(i)
    return artificial, natural, cuts, unobservable, omissions, jumps, step_excursions


def stats(values):
    if not values:
        return None
    return dict(n=len(values), median=round(median(values),5),
                p95=round(quantiles(values, n=20, method="inclusive")[-1],5)
                if len(values)>1 else values[0], max=round(max(values),5))


def time_accuracy(plan, truth, info, desired):
    pts = info[1]
    slots = plan["slots"]
    output = [Fraction(slot["target_pts"]) for slot in slots]
    require(output == pts, "Plan changes presentation order or input PTS")
    native_end = pts[-1]+info[2] if info[2] else None
    plan_end = plan["timeline"]["end_pts"]
    require((Fraction(plan_end) if plan_end is not None else None)==native_end, "Plan changes clip end")
    require(all(Fraction(slot["duration"])==after-before for slot,before,after in
                zip(slots[:-1], output[:-1], output[1:], strict=True)), "Plan changes a display span")
    require(plan["timeline"]["audio_action"] == "preserve_input_clock", "Audio clock contract changed")
    estimates = plan["original_timing"]
    used = set(plan["retained_original_indices"])
    known, nominal, estimated, covered, cfr_estimated = [], [], [], [], []
    for i, frame in enumerate(truth["frames"]):
        if i not in used or frame["artificial_duplicate"]:
            continue
        original = Fraction(frame["original_pts"], truth["clock"])
        guess = Fraction(estimates[i]["estimate"])
        a,b = map(Fraction, estimates[i]["search_interval"])
        known.append(i)
        nominal.append(float(abs(pts[i]-original))*1000)
        error = float(abs(guess-original))*1000
        estimated.append(error)
        if estimates[i]["basis"] == "qualified_cfr_model":
            cfr_estimated.append(error)
        covered.append(a<=original<=b)
    alternate = plan["optional_original_cfr"]
    if alternate:
        grid = alternate["slots"]
        origin, end = Fraction(grid[0]["target_pts"]), native_end
        ticks = [Fraction(slot["target_pts"]) for slot in grid]
        step = 1/Fraction(alternate["rate"])
        require(origin == pts[0] and ticks[-1]+Fraction(grid[-1]["duration"])==end
                and all(b-a==step for a,b in zip(ticks,ticks[1:])),
                "Optional CFR changes endpoints or uses variable starts")
    return dict(baseline_error_ms=stats(nominal), estimated_error_ms=stats(estimated),
                model_only_error_ms=stats(cfr_estimated), search_interval_coverage=sum(covered)/len(covered)
                if known else None, max_pts_shift_ms=max(float(abs(a-b))*1000 for a,b in zip(pts,output)),
                max_interval_error_ms=max((float(abs((b-a)-(v-u)))*1000 for a,b,u,v in
                    zip(pts,pts[1:],output,output[1:])), default=0.),
                global_start_error_ms=float(output[0]-pts[0])*1000,
                global_end_error_ms=float(Fraction(plan_end)-native_end)*1000
                if native_end is not None else None,
                end_error_vs_reference_ms=float(native_end-Fraction(
                    truth.get("expected_video_end",truth["scene_duration"]),truth["clock"]))*1000
                if native_end is not None else None,
                optional_cfr=alternate["rate"] if alternate else None,
                optional_cfr_frames=len(alternate["slots"]) if alternate else 0,
                auto_replacements=len(desired))


def clock_contract():
    """Exercise shifted VFR, cut/hold vetoes, and inconclusive qualification."""
    sys.path.insert(0,str(ANALYZER.parent))
    from detect import ARTIFICIAL, CUT, ORIGINAL
    from plan import make_plan

    pts = [Fraction(11)+Fraction(i*40+(i%3)*3,1000) for i in range(24)]
    spans = [b-a for a,b in zip(pts,pts[1:])] + [Fraction(19,1000)]
    audio = [dict(index=1,time_base="1/48000",start_pts=528000)]

    def plan(repeats, supported=True, durations=spans):
        labels = {i: ARTIFICIAL for i in repeats}
        labels[14] = CUT
        classes = [dict(label=labels.get(i,ORIGINAL),confidence=.99) for i in range(len(pts))]
        return make_plan(pts,durations,Fraction(1,1000),supported,audio,Fraction(1,25),
                         classes,[],[(9,11)],[])

    approved = plan((2,6,10,13,17))
    timeline = approved["timeline"]
    require(timeline["format"]=="vfr" and not approved["optional_original_cfr"] and
            [Fraction(slot["target_pts"]) for slot in approved["slots"]]==pts and
            Fraction(timeline["end_pts"])==pts[-1]+spans[-1] and timeline["audio"]==audio,
            "Shifted VFR timeline or audio anchor changed")
    require(approved["qualification"]["interpolation_slots"]==[2,6,17],
            "Cut or hold veto failed")
    for rejected in (plan((2,7,8,10,13,17)),plan((2,17)),plan((2,6,17),supported=False),
                     plan((2,6,17),durations=spans[:-1]+[None])):
        require(rejected["qualification"]["status"]=="review" and not rejected["interpolation"],
                "Unsafe or undersupported plan was qualified")
    return dict(native_start="11", approved_slots=[2,6,17], hold_and_cut_vetoes=[10,13])



def evaluate(plan, truth, info):
    artificial, natural, cuts, ambiguous, omissions, jumps, step_excursions = labels(truth)
    source_pts = [Fraction(f["pts"], truth["clock"]) for f in truth["frames"]]
    require(source_pts == info[1], "Fixture PTS no longer agree with generated oracle")
    found = {f["index"] for f in plan["events"] if f["label"]=="artificial_repeat"}
    reported_cuts = set(plan["scene_cut_indices"])
    uncertain = {f["index"] for f in plan["events"] if f["label"]=="ambiguous"}
    require(all(0 <= event["confidence"] <= 1 for event in plan["events"]),
            "Events require numeric confidence")
    replacement = {i for i,s in enumerate(plan["slots"]) if s["action"]=="interpolate"}
    require(replacement == set(plan["qualification"]["interpolation_slots"]) and
            set(plan["retained_original_indices"]) == set(range(len(info[1])))-replacement,
            "Slots, qualification and retained sources disagree")
    require(all(i in replacement or slot["source"]==i for i,slot in enumerate(plan["slots"])),
            "A keep slot changed its source frame")
    protected = {i for h in plan["protected_holds"] for i in range(h["first"],h["last"]+1)}
    crossings = []
    for request in plan["interpolation"]:
        left,right,target = request["left"],request["right"],Fraction(request["target_pts"])
        a,b = Fraction(request["left_pts"]),Fraction(request["right_pts"])
        require(Fraction(request["left_source_pts"])==info[1][left] and
                Fraction(request["right_source_pts"])==info[1][right], "Anchor source PTS changed")
        require(a<target<b and Fraction(request["alpha"]) == (target-a)/(b-a),
                "Nonphysical interpolation interval")
        require(not any(left<c<=right for c in reported_cuts), "Interpolation crosses detected cut")
        require(protected.isdisjoint(range(left,right+1)), "Interpolation touches a protected hold")
        if any(left<c<=right for c in cuts):
            crossings.append((left,right))
    visible = artificial-ambiguous
    visible_hits = len(found & visible)
    false_count = len(found-artificial)
    output = dict(
        score=detection(found, artificial, natural, cuts),
        ablations={k:detection(v, artificial, natural, cuts) for k,v in plan["ablations"].items()},
        targets=dict(total=len(artificial), visible=len(artificial-ambiguous),
                     ambiguous=len(ambiguous), ambiguous_indices=sorted(ambiguous),
                     found_ambiguous=len(found & ambiguous),
                     visible_recall=visible_hits/len(visible) if visible else None,
                     visible_precision=visible_hits/(visible_hits+false_count)
                     if visible_hits+false_count else None,
                     intentional_indistinguishable=sorted(f["index"] for f in truth["frames"]
                                                           if f.get("intentional_isolated_repeat"))),
        ambiguous_output=dict(count=len(uncertain), artificial=len(uncertain & artificial),
                              natural=len(uncertain & natural)),
        jumps=detection(plan["suspected_motion_gaps"], jumps),
        step_excursions=detection(plan["suspected_motion_gaps"], step_excursions),
        omitted_states=detection(plan["suspected_motion_gaps"], omissions),
        cuts=detection(reported_cuts, cuts), class_counts=dict(Counter(f["label"] for f in plan["events"])),
        qualification=plan["qualification"], replaced=detection(replacement,artificial,natural,cuts),
        interpolation_crossings=crossings, timing=time_accuracy(plan, truth, info, replacement),
        local_sections=len(plan["local_cadences"]), frames=len(plan["slots"]),
        flow_pairs=plan["flow_pairs"], structural_pairs=plan["structural_pairs"])
    return output


def baselines(work, baseline, source, info, root, truth):
    artificial, natural, cuts, *_ = labels(truth)
    output = root / "phase1"
    watch = root / "phase1.time"
    run(work, [sys.executable, "-B", str(baseline), str(source), str(output)], timing=watch)
    with (output/"frames.csv").open(newline="", encoding="utf-8") as file:
        rows = list(csv.DictReader(file))
    base = Fraction(info[0]["time_base"])
    require([int(row["pts"])*base for row in rows] == info[1], "Baseline presentation PTS changed")
    found = {int(row["frame"]) for row in rows if row["classification"] in ("visual","predicted")}
    phase1 = dict(score=detection(found, artificial, natural,cuts), performance=resources(watch))
    for file in output.glob("*.json"):
        file.rename(file.with_suffix(".scratch"))
    _, _, removed, perf = convert(work, source, root/"mpdecimate.nut", decimate=True, source_info=info)
    return phase1, dict(score=detection(removed, artificial, natural,cuts), performance=perf)


def selection(work, path, suite):
    if suite != "holdout":
        manifest = json.loads((path/"manifest.json").read_text())
        for case, entry in manifest["cases"].items():
            for variant, v in entry["variants"].items():
                yield case,variant,path/"media"/v["file"],path/"truth"/entry["truth"],v["sha256"]
    if suite != "phase1":
        root = work.path/"holdout"
        holdout = make_holdout(work, root)
        write_json(work.path/"01-holdout-provenance.json",holdout)
        for case, entry in holdout.items():
            for variant,file in entry["variants"].items():
                yield case,variant,root/file,root/f"{case}.oracle",entry["sha256"][variant]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--corpus", type=Path, default=ROOT/"build/adaptive-cadence-fixtures")
    parser.add_argument("--suite", choices=("all","phase1","holdout"), default="all")
    parser.add_argument("--case", action="append", choices=CASES+tuple(RECIPES))
    parser.add_argument("--variant", action="append", choices=VARIANTS)
    parser.add_argument("--without-comparisons", action="store_true")
    args = parser.parse_args()
    work = Workspace("adaptive-cadence", "phase2")
    baseline = pinned_prototype(work,sys.executable)[0] if not args.without_comparisons else None
    result = dict(schema=1, phase1_baseline=PHASE1_BASELINE, clock_contract=clock_contract(),
                  ffmpeg=run(work,["ffmpeg","-version"]).decode().splitlines()[0], cases={})
    for case, variant, source, oracle, checksum in selection(work,args.corpus.resolve(),args.suite):
        if (args.case and case not in args.case) or (args.variant and variant not in args.variant):
            continue
        name = f"{case}-{variant}"
        print(f"Validate {name}", flush=True)
        directory = work.path/name
        directory.mkdir()
        output, watch = directory/"plan.json", directory/"process.time"
        run(work,[sys.executable,"-B",str(ANALYZER),str(source),str(output)],timing=watch)
        plan = json.loads(output.read_text())
        require(plan["source_sha256"]==checksum, "Analysis used a file outside the fixture manifest")
        info = video_info(work,source)
        # Truth is read after the media-only analyzer has exited.
        truth = json.loads(oracle.read_text())
        score = evaluate(plan,truth,info)
        score["performance"] = resources(watch)
        if baseline:
            score["phase1"],score["mpdecimate"] = baselines(work,baseline,source,info,directory,truth)
        result["cases"][name] = score
        write_json(work.path/"00-results.json",result)
    require(bool(result["cases"]), "No selected validation inputs")
    work.success()
    print(f"Report test-work/reports/{work.id}", flush=True)


if __name__ == "__main__":
    main()
