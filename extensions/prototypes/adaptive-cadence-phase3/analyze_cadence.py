#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Read-only cadence analysis and independently checked native repair planning."""
import argparse
from fractions import Fraction
import hashlib
import json
from pathlib import Path
import sys
import time

import cv2 as cv

from evidence import candidate_distances, collect, partition
from validate import process

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"adaptive-cadence-phase2"))
from detect import ARTIFICIAL, UNKNOWN, classify
from observe import RADIUS, decode, probe
from plan import make_plan, request, estimates


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream,"sha256").hexdigest()


def native_plan(pts,spans,base,supported,audio,nominal,classes,sections,holds,gaps,confirmed,audit):
    confirmed = set(confirmed)
    choices = []
    for i,c in enumerate(classes):
        if i in confirmed:
            choices.append(dict(label=ARTIFICIAL,confidence=.94,
                                evidence="verified_spatial_content_and_independent_cadence"))
        elif c["label"]==ARTIFICIAL:
            choices.append(dict(label=UNKNOWN,confidence=.55,
                                evidence="phase2_diagnosis_without_independent_cadence_confirmation"))
        else:
            choices.append(c)
    plan = make_plan(pts,spans,base,supported,audio,nominal,choices,sections,holds,gaps)
    # Phase 3 plans address native slots only. Keep the actual anchor clock
    # even when Phase 2's separate acquisition-grid estimator could fit a model.
    plan.pop("optional_original_cfr")
    plan["original_timing"] = estimates(pts,nominal,choices,None)
    jobs = []
    for i,slot in enumerate(plan["slots"]):
        if slot["action"]!="interpolate":
            continue
        if not audit or i not in confirmed:
            raise RuntimeError("Plan attempted to authorize an unverified position")
        job = request(pts[i],slot["left"],slot["right"],pts,choices)
        job["evidence_score"] = audit["evidence_f1"]
        plan["slots"][i] = dict(job,duration=slot["duration"])
        jobs.append(job)
    plan["interpolation"] = jobs
    if not audit:
        plan["qualification"]["reasons"].append("no_independently_confirmed_hypothesis")
    return plan


def analyze(source,max_refinements=3):
    timer=time.monotonic()
    cv.setNumThreads(1)
    cv.ocl.setUseOpenCL(False)
    identity=digest(source)
    pts,spans,base,supported,audio,ordinal=probe(source)
    rows,nominal=decode(source,pts,base,ordinal)
    classes,sections,holds,ablations,gaps=classify(rows,pts,nominal)
    items=collect(rows,classes,pts,nominal,holds)
    windows=partition(len(items),RADIUS)
    decode_seconds=time.monotonic()-timer
    hypotheses=process(items,windows,nominal,max_refinements)
    phase2=ablations["with_flow"]
    confirmed=hypotheses["confirmed_positions"]
    audit=hypotheses["attempts"][-1].get("audit") if hypotheses["accepted"] else None
    plan=native_plan(pts,spans,base,supported,audio,nominal,classes,sections,holds,gaps,confirmed,audit)
    if digest(source)!=identity:
        raise ValueError("Source changed during read-only analysis")
    plan.update(schema=1,algorithm="adaptive-cadence-phase3-native-hypothesis",
                source_sha256=identity,video_stream=ordinal,
                hypothesis_status=hypotheses["termination"],
                target_timing="native_presentation_only")
    result=dict(schema=1,source_sha256=identity,video_stream=ordinal,
                windows=[vars(w) for w in windows],observations=[o.record() for o in items],
                candidate_distances=candidate_distances(items,phase2),
                phase2_diagnostics=phase2,confirmed_by_hypothesis=confirmed,
                diagnostics_union=sorted(set(phase2)|set(confirmed)),
                phase2_motion_gap_diagnostics=gaps, hypothesis_search=hypotheses,
                qualification=plan["qualification"],
                native_timeline={**plan["timeline"],"frames":len(pts)},
                processing=dict(evidence_seconds=round(decode_seconds,4),
                                total_seconds=round(time.monotonic()-timer,4)),
                score_definition="unscaled descriptive evidence scores; not calibrated probabilities")
    return result,plan


def markdown(report):
    search=report["hypothesis_search"]
    q=report["qualification"]
    timeline=report["native_timeline"]
    lines=["# Cadence analysis","",
           f"Native timeline {timeline['format'].upper()} · {timeline['frames']} frames · "
           f"start {timeline['start_pts']} s · end {timeline['end_pts']} s","",
           f"Decision **{search['termination']}** · qualification **{q['status']}**","",
           f"Phase 2 diagnoses {len(report['phase2_diagnostics'])}. Independently modelled and "
           f"content-verified positions {len(report['confirmed_by_hypothesis'])}. "
           f"Approved native slots {len(q['interpolation_slots'])}.","",
           "Evidence scores describe the observations and are uncalibrated.",
           "Derivation, screening and final audit use separate windows.",""]
    for attempt in search["attempts"]:
        lines += [f"## Hypothesis {attempt['number']}","",f"Decision **{attempt['decision']}**.",
                  "",f"Derivation `{attempt['hypothesis']['rationale']}` with F1 "
                  f"{attempt['derivation']['f1']:.3f}.",""]
        for model in attempt["hypothesis"]["models"]:
            extra=f" and gap motif `{model['motif']}`" if model["motif"] else ""
            lines.append(f"- {model['family']} on {model['clock']} with period "
                         f"{model['period']}, origin {model['origin']}{extra}. "
                         f"Frame domain [{model['start_frame']}, {model['stop_frame_exclusive']}).")
        lines+=["","Projected positions","",
                ", ".join(map(str,attempt["predicted_positions"])) or "None.",""]
        for key in ("screen","audit"):
            check = attempt.get(key)
            if not check:
                continue
            lines += [f"### {key.title()}","",
                      f"Tested {check['tested']}, confirmed {check['confirmed']}, contradicted "
                      f"{check['contradicted']}, unverifiable {check['unverifiable']}, "
                      f"unexplained observations {check['unexplained_observations']}. "
                      f"Evidence F1 {check['evidence_f1']:.3f}.","",
                      "| Window | Frame | PTS in seconds | Decision | Evidence |",
                      "| --- | ---: | ---: | --- | --- |"]
            for region in check["regions"]:
                for event in region["predicted"]:
                    reason=event["reason"]
                    if "near_offset_frames" in event:
                        reason+=f"; nearby observed offset {event['near_offset_frames']:+d} frames"
                    lines.append(f"| {region['window']} | {event['index']} | {event['pts']} | "
                                 f"{event['status']} | {reason.replace(';',',')} |")
                for event in region["missed"]:
                    lines.append(f"| {region['window']} | {event['index']} | {event['pts']} | "
                                 "unpredicted_confirmation | spatial evidence outside projection |")
            for event in check["uncovered_confirmed"]:
                lines.append(f"| – | {event['index']} | {event['pts']} | outside_model_coverage | "
                             "spatial evidence outside represented segment |")
            lines.append("")
        if attempt.get("refinement_signals") or attempt.get("audit_signals"):
            lines += ["Contradiction signals " + ", ".join(attempt.get("refinement_signals",
                                                                    attempt.get("audit_signals",[]))) + ".",""]
        if attempt.get("next_rationale"):
            lines += [f"Next derivation `{attempt['next_rationale']}`.",""]
    if search["content_gate"]:
        approved=set(q["interpolation_slots"])
        lines += ["## Content gate for all projected slots","",
                  "| Frame | PTS in seconds | Content | Reason | Native plan |",
                  "| ---: | ---: | --- | --- | --- |"]
        for event in search["content_gate"]:
            action="approved" if event["index"] in approved else "keep"
            lines.append(f"| {event['index']} | {event['pts']} | {event['status']} | "
                         f"{event['reason']} | {action} |")
        lines.append("")
    return "\n".join(lines)+"\n"


def write_new(path,data):
    with path.open("x",encoding="utf-8") as file:
        file.write(data)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source",type=Path)
    parser.add_argument("--report",type=Path,required=True,help="New machine-readable JSON report")
    parser.add_argument("--markdown",type=Path,help="New human-readable report (defaults beside JSON)")
    parser.add_argument("--plan",type=Path,help="Optional new native timeline plan")
    parser.add_argument("--max-refinements",type=int,default=3)
    args=parser.parse_args()
    args.markdown=args.markdown or args.report.with_suffix(".md")
    paths=[args.report,args.markdown]+([args.plan] if args.plan else [])
    if not args.source.is_file() or args.max_refinements<0:
        parser.error("Provide a regular media file and a nonnegative refinement limit")
    if len(set(p.resolve() for p in paths))!=len(paths) or any(
            p.exists() or p.is_symlink() or not p.parent.is_dir() for p in paths):
        parser.error("Reports and plan need distinct, new paths in existing directories")
    try:
        report,plan=analyze(args.source.resolve(),args.max_refinements)
        write_new(args.report,json.dumps(report,indent=2,allow_nan=False)+"\n")
        write_new(args.markdown,markdown(report))
        if args.plan:
            write_new(args.plan,json.dumps(plan,indent=2,allow_nan=False)+"\n")
    except (ValueError,RuntimeError,OSError) as exc:
        parser.exit(2,f"Cadence analysis failed: {exc}\n")
    print(f"{report['hypothesis_search']['termination']}: "
          f"{len(plan['interpolation'])} independently checked native slots")


if __name__=="__main__":
    main()
