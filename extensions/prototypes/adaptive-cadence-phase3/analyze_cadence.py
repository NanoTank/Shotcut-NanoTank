#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Read-only cadence analysis and independently checked native repair planning."""
import argparse
import json
from pathlib import Path
import subprocess
import sys

from analysis_engine import analyze
from artifacts import require, require_new, write


def markdown(report):
    search=report["hypothesis_search"]
    timeline=report["native_timeline"]
    lines=["# Cadence analysis","",
           f"Native timeline {timeline['format'].upper()} · {timeline['frames']} frames · "
           f"start {timeline['start_pts']} s · end {timeline['end_pts']} s","",
           f"Decision **{search['termination']}** · analysis only","",
           f"Phase 2 diagnoses {len(report['phase2_diagnostics'])}. Independently modelled and "
           f"content-verified positions {len(report['confirmed_by_hypothesis'])}.","",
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
        lines += ["## Content gate for all projected slots","",
                  "| Frame | PTS in seconds | Content | Reason |",
                  "| ---: | ---: | --- | --- |"]
        for event in search["content_gate"]:
            lines.append(f"| {event['index']} | {event['pts']} | {event['status']} | "
                         f"{event['reason']} |")
        lines.append("")
    return "\n".join(lines)+"\n"


def main():
    from repair_plan import create, inspect_slot, validate_plan
    from approval import approve, validate_approval

    parser=argparse.ArgumentParser(description=__doc__)
    modes=parser.add_subparsers(dest="mode",required=True)
    view=modes.add_parser("analyze",help="Read media and save analysis only")
    view.add_argument("source",type=Path)
    view.add_argument("--report",type=Path,required=True,help="New analysis JSON")
    view.add_argument("--markdown",type=Path,help="New human-readable report (defaults beside JSON)")
    view.add_argument("--max-refinements",type=int,default=3)
    plan=modes.add_parser("plan",help="Create a sealed, unapproved plan from verified analysis")
    plan.add_argument("source",type=Path)
    plan.add_argument("--analysis",type=Path,required=True)
    plan.add_argument("--output",type=Path,required=True)
    plan.add_argument("--exclude",type=int,action="append",default=[],help="Disable a proposed frame index")
    check=modes.add_parser("validate",help="Check a plan against the source with a fresh analysis")
    check.add_argument("source",type=Path)
    check.add_argument("--plan",type=Path,required=True)
    item=modes.add_parser("inspect",help="Show the evidence and disposition for a frame")
    item.add_argument("--plan",type=Path,required=True)
    item.add_argument("--slot",type=int,required=True)
    consent=modes.add_parser("approve",help="Save an explicit selection for future repair")
    consent.add_argument("source",type=Path)
    consent.add_argument("--plan",type=Path,required=True)
    consent.add_argument("--output",type=Path,required=True)
    choice=consent.add_mutually_exclusive_group(required=True)
    choice.add_argument("--slot",type=int,action="append",help="Select a proposed frame index")
    choice.add_argument("--all-proposed",action="store_true",help="Explicitly select all proposed slots")
    choice.add_argument("--none",action="store_true",help="Save a disabled selection")
    examine=modes.add_parser("validate-approval",help="Recheck an approval, its plan and its source")
    examine.add_argument("source",type=Path)
    examine.add_argument("--plan",type=Path,required=True)
    examine.add_argument("--approval",type=Path,required=True)
    argv=sys.argv[1:]
    # Retain the report-only spelling used before the dedicated planning step.
    if argv and not argv[0].startswith("-") and argv[0] not in (
            "analyze","plan","validate","inspect","approve","validate-approval"):
        argv=["analyze",*argv]
    args=parser.parse_args(argv)
    try:
        if args.mode=="analyze":
            require(args.source.is_file() and args.max_refinements>=0,
                    "Provide a regular media file and a nonnegative refinement limit")
            human=args.markdown or args.report.with_suffix(".md")
            require_new([args.report,human])
            report=analyze(args.source.resolve(),args.max_refinements)
            write(args.report,report)
            write(human,markdown(report))
            print(f"{report['hypothesis_search']['termination']}: "
                  f"{len(report['confirmed_by_hypothesis'])} verified observations")
        elif args.mode=="plan":
            require_new([args.output])
            document=create(args.source.resolve(),args.analysis,args.exclude,analyze)
            write(args.output,document)
            print(f"Unapproved plan saved: {len(document['proposed_indices'])} proposed slots")
        elif args.mode=="validate":
            document=validate_plan(args.source.resolve(),args.plan,analyze)
            print(f"Source and detected evidence verified: {len(document['proposed_indices'])} proposed slots")
        elif args.mode=="inspect":
            print(json.dumps(inspect_slot(args.plan,args.slot),ensure_ascii=False,indent=2))
        elif args.mode=="approve":
            require_new([args.output])
            choice="disabled" if args.none else "all_proposed" if args.all_proposed else "slots"
            document=approve(args.source.resolve(),args.plan,choice,args.slot or (),analyze)
            write(args.output,document)
            print(f"Explicit selection recorded: {len(document['slots'])} native slots; media unchanged")
        else:
            document=validate_approval(args.source.resolve(),args.plan,args.approval,analyze)
            print(f"Source, plan and selection verified: {len(document['slots'])} native slots")
    except (ValueError,RuntimeError,OSError,KeyError,TypeError,subprocess.CalledProcessError) as exc:
        # Keep local paths out of reports and terminal diagnostics.
        message=str(exc)
        for value in vars(args).values():
            if isinstance(value,Path):
                message=message.replace(str(value.resolve()),"<local file>")
        parser.exit(2,f"Cadence operation refused: {message}\n")


if __name__=="__main__":
    main()
