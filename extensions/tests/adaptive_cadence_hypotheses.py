#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Compare the read-only Phase 3 hypothesis gate with the frozen Phase 2 detector."""
import argparse
from collections import Counter
from fractions import Fraction
import json
from pathlib import Path
import sys

from workspace import ROOT, Workspace

sys.path[:0]=[str(ROOT/"extensions/tests/cadence_phase1"),str(ROOT/"extensions/tests/cadence_phase2"),
              str(ROOT/"extensions/tests/cadence_hypotheses"),
              str(ROOT/"extensions/prototypes/adaptive-cadence-phase3")]
from holdout import make as make_holdouts
from fixtures import build as make_fixtures
from media import require, resources, run, sha256, write_json
from repair_plan import build as build_plan

BASELINE = ROOT/"extensions/prototypes/adaptive-cadence-phase2/analyze.py"
CLI = ROOT/"extensions/prototypes/adaptive-cadence-phase3/analyze_cadence.py"
PHASE2 = "4cccf4605b90c64133ffe20983fff214df1568f6"


def score(found,targets,natural=frozenset()):
    found,targets=set(found),set(targets)
    tp=len(found & targets)
    fp=len(found-targets)
    fn=len(targets-found)
    return dict(tp=tp,fp=fp,fn=fn,fp_natural=len((found-targets)&natural),
                fp_intact=len((found-targets)-natural),
                precision=tp/len(found) if found else None,recall=tp/len(targets) if targets else None,
                f1=2*tp/(2*tp+fp+fn) if 2*tp+fp+fn else None)


def corpus(work,args):
    if args.suite in ("phase1","all"):
        manifest=json.loads((args.corpus/"manifest.json").read_text())
        for case,row in manifest["cases"].items():
            for variant,entry in row["variants"].items():
                yield case,variant,args.corpus/"media"/entry["file"],args.corpus/"truth"/row["truth"],entry["sha256"]
    if args.suite in ("holdout","all"):
        root=work.path/"holdout"
        for case,row in make_holdouts(work,root).items():
            for variant,name in row["variants"].items():
                yield case,variant,root/name,root/f"{case}.oracle",row["sha256"][variant]
    if args.suite in ("focused","all"):
        root=work.path/"focused"
        manifest=make_fixtures(work,root,args.case)
        write_json(work.path/"01-fixture-provenance.json",manifest)
        for case,row in manifest.items():
            for variant,name in row["variants"].items():
                yield case,variant,root/name,root/f"{case}.oracle",row["sha256"][variant]


def evaluate(before,after,plan,oracle,limit):
    truth=oracle["frames"]
    expected={f["index"] for f in truth if f["artificial_duplicate"]}
    natural={f["index"] for f in truth if f["natural_repetition"]}
    cuts={f["index"] for f in truth if f["scene_change"]}
    base=[e["index"] for e in before["events"] if e["label"]=="artificial_repeat"]
    approved=set(before["qualification"]["interpolation_slots"])
    modern={i for i,s in enumerate(plan["slots"]) if s["action"]=="interpolate"}
    confirmed=set(after["confirmed_by_hypothesis"])
    require(base==after["phase2_diagnostics"],"Detector no longer matches the frozen Phase 2 baseline")
    require(modern==set(plan["qualification"]["interpolation_slots"]) and modern<=confirmed,
            "Output plan contains an unverified approval")
    require(all(i in modern or (s["action"]=="keep" and s["source"]==i)
                for i,s in enumerate(plan["slots"])), "Unapproved original changed")
    pts=[Fraction(f["pts"],oracle["clock"]) for f in truth]
    require([Fraction(s["target_pts"]) for s in plan["slots"]]==pts and
            [Fraction(s["target_pts"]) for s in before["slots"]]==pts and
            [s["duration"] for s in plan["slots"]]==[s["duration"] for s in before["slots"]],
            "Native PTS or durations changed")
    require(plan["timeline"]==before["timeline"] and "optional_original_cfr" not in plan,
            "Plan changed source timeline or supplied an alternate clock")
    crossing=[i for i in modern if any(plan["slots"][i]["left"]<cut<=plan["slots"][i]["right"]
                                      for cut in cuts)]
    search=after["hypothesis_search"]
    attempts=search["attempts"]
    require(len(attempts)<=limit+1,"Hypothesis loop exceeded the configured refinement bound")
    require(bool(search["accepted"]) or not modern,"Fallback granted automatic repair")
    checked=search.get("content_gate",[])
    require(not checked or {r["index"] for r in checked if r["status"]=="confirmed"}==confirmed,
            "Final verification ledger disagrees with confirmed positions")
    role={i:w["role"] for w in after["windows"] for i in range(w["start"],w["stop"])}
    audit=None
    for attempt in attempts:
        require(all(role[r["index"]]=="screen" for region in attempt["screen"]["regions"]
                    for r in region["predicted"]), "Wrong evidence partition during screening")
        if "audit" in attempt:
            require(audit is None and attempt is attempts[-1],"Sealed audit was reused")
            audit=attempt["audit"]
            require(all(role[r["index"]]=="audit" for region in audit["regions"]
                        for r in region["predicted"]), "Wrong evidence partition during audit")
    case=oracle.get("case")
    families={"P01":{"integer"},"P02":{"pattern"},"P03":{"fractional"},
              "P04":{"integer"},"P05":{"time"},"P10":{"integer"}}
    if case in families:
        require(search["accepted"] and {m["family"] for m in search["accepted"]["models"]}==families[case],
                f"{case}: planted model family wasn't confirmed")
    if case in ("P04","P10"):
        require(len(search["accepted"]["models"])==2 and len(attempts)>=2,
                f"{case}: local cadence change didn't refine the global model")
    if case=="P01":
        require(audit and any(r["index"]==157 and r["image_verdict"]=="contradicted"
                            for region in audit["regions"] for r in region["predicted"])
                and 157 not in modern, "Known missing repeat did not produce an independent contradiction")
    if case in ("P06","P07","P08","P09"):
        require(not modern, f"{case}: abstention control granted automatic repair")
    raw_forecasts={r["index"] for region in audit["regions"] for r in region["predicted"]} if audit else set()
    reserved_truth={i for i in expected if role.get(i)=="audit"}
    projected=set(attempts[-1]["predicted_positions"]) if attempts and search["accepted"] else set()
    out=dict(phase2_detection=score(base,expected,natural),
             phase3_diagnostics=score(after["diagnostics_union"],expected,natural),
             phase3_verified_predictions=score(confirmed,expected,natural),
             phase2_approvals=score(approved,expected,natural),
             phase3_approvals=score(modern,expected,natural),
             approved_indices=sorted(modern),false_approval_indices=sorted(modern-expected),
             truth_cut_crossings=crossing,
             termination=search["termination"],models=search["accepted"],
             attempts=[dict(decision=a["decision"],family=[m["family"] for m in a["hypothesis"]["models"]],
                            signals=a.get("refinement_signals",a.get("audit_signals",[])),
                            evidence_f1=a["screen"]["evidence_f1"]) for a in attempts],
             rate_kind=plan["timeline"]["format"],frames=len(pts),
             forecasts_not_content_confirmed=len(projected-confirmed),
             forecast_observations=dict(Counter(after["observations"][i]["content_verdict"]
                                                   for i in projected-confirmed)),
             coverage=dict(derivation=sum(x=="derive" for x in role.values()),
                           screen=sum(x=="screen" for x in role.values()),
                           audit=sum(x=="audit" for x in role.values())),
             sealed_audit_forecast=score(raw_forecasts,reserved_truth,natural) if audit else None,
             sealed_audit_image_verdicts={k:audit[k] for k in ("tested","confirmed","contradicted",
                     "unverifiable","supported_windows","all_segments_supported","passes")} if audit else None)
    return out


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--corpus",type=Path,default=ROOT/"build/adaptive-cadence-fixtures")
    parser.add_argument("--suite",choices=("all","phase1","holdout","focused"),default="all")
    parser.add_argument("--case",action="append")
    parser.add_argument("--variant",choices=("lossless","high","low"),action="append")
    parser.add_argument("--max-refinements",type=int,default=3)
    args=parser.parse_args()
    args.corpus=args.corpus.resolve()
    require(args.max_refinements>=0,"Refinement limit must be nonnegative")
    work=Workspace("adaptive-cadence","hypothesis-regression")
    report={"schema":1,"phase2_baseline":PHASE2,"max_refinements":args.max_refinements,"cases":{}}
    for case,variant,source,truth,checksum in corpus(work,args):
        if (args.case and case not in args.case) or (args.variant and variant not in args.variant):
            continue
        label=f"{case}-{variant}"
        print(f"Analyze {label}",flush=True)
        directory=work.path/label
        directory.mkdir()
        basefile=directory/"baseline.json"
        newfile=directory/"decisions.json"
        planfile=directory/"native-plan.json"
        basetime,newtime=directory/"phase2.time",directory/"phase3.time"
        run(work,[sys.executable,"-B",str(BASELINE),str(source),str(basefile)],timing=basetime)
        run(work,[sys.executable,"-B",str(CLI),"analyze",str(source),"--report",str(newfile),
                  "--max-refinements",str(args.max_refinements)],timing=newtime)
        before,after=(json.loads(p.read_text()) for p in (basefile,newfile))
        plan=build_plan(after)
        write_json(planfile,plan)
        require(before["source_sha256"]==after["source"]["sha256"]==sha256(source)==checksum,
                "Read-only analyzer changed or used a different input file")
        # Ground truth is loaded only after both analyzers have finished.
        result=evaluate(before,after,plan["native_plan"],json.loads(truth.read_text()),args.max_refinements)
        result["performance"]={"phase2":resources(basetime),"phase3":resources(newtime)}
        result["processing"]=after["processing"]
        report["cases"][label]=result
        # The aggregate survives central cleanup. Retain two focused, complete
        # decision ledgers as compact examples within the report budget.
        basefile.rename(basefile.with_suffix(".scratch"))
        if label not in ("P01-lossless","P04-low"):
            for p in (newfile,planfile):
                p.rename(p.with_suffix(".scratch"))
        write_json(work.path/"00-results.json",report)
        require(not result["false_approval_indices"] and not result["truth_cut_crossings"],
                f"{label}: unsafe approval against independent oracle")
    require(bool(report["cases"]),"No selected comparison inputs")
    work.success()
    print(f"Report test-work/reports/{work.id}",flush=True)


if __name__=="__main__":
    main()
