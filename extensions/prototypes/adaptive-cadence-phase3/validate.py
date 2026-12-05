# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Independent confirmation, bounded refinement and reusable outcome ledger."""
from collections import Counter

from derive import derive
from evidence import CONFIRMED, CONTRADICTED, UNKNOWN
from refine import feedback, in_models, inspect_windows, refine


def evaluation(items,windows,hypothesis,role):
    regions = inspect_windows(items,windows,hypothesis,role)
    rows = [r for region in regions for r in region["predicted"]]
    image_status = Counter(r["image_verdict"] for r in rows)
    hit,conflict,unknown = (image_status[k] for k in (CONFIRMED,CONTRADICTED,UNKNOWN))
    outside = [i for window in windows if window.role==role
               for i in range(window.start,window.stop)
               if not in_models(hypothesis,i) and items[i].verdict()[0]==CONFIRMED]
    missed = sum(len(r["missed"]) for r in regions)+len(outside)
    precision = hit/(hit+conflict) if hit+conflict else 0.
    coverage = hit/(hit+missed) if hit+missed else 0.
    supported = [r for r in regions if r["confirmed"]>=1]
    hard_conflict_windows = sum(
        sum(x["status"]==CONTRADICTED for x in r["predicted"])>=2
        and r["raw_conflicts"]>r["confirmed"] for r in regions)
    component_coverage = all(any(region["confirmed"] and model.start<region["stop"] and
                                 region["start"]<model.stop and
                                 any(x["image_verdict"]==CONFIRMED and model.start<=x["index"]<model.stop
                                     for x in region["predicted"])
                                 for region in regions) for model in hypothesis.models)
    total = max(1,len(items))
    separated = len(supported)>=2 and supported[-1]["start"]-supported[0]["start"]>=total/6
    meets = (hit>=3 and separated and component_coverage and precision>=.82 and coverage>=.70
             and hard_conflict_windows<2)
    return dict(role=role,tested=len(rows),confirmed=hit,contradicted=conflict,unverifiable=unknown,
                unexplained_observations=missed,
                uncovered_confirmed=[dict(index=i,pts=str(items[i].pts)) for i in outside],
                confirmation_share=precision,coverage_share=coverage,
                evidence_f1=2*hit/max(1,2*hit+conflict+missed),supported_windows=len(supported),
                independent_conflict_windows=hard_conflict_windows,
                separated_support=separated,all_segments_supported=component_coverage,
                passes=meets,regions=regions)


def process(items,windows,nominal,max_refinements=3):
    if max_refinements<0:
        raise ValueError("Maximum refinements must be nonnegative")
    initial = derive(items,windows,nominal)
    history,ledger = [],{}
    if not initial:
        return dict(termination="no_initial_hypothesis",attempts=history,ledger=ledger,
                    accepted=None,confirmed_positions=[],content_gate=[],max_refinements=max_refinements)
    current = initial[0]
    seen = set()
    accepted = None
    termination = "no_justified_refinement"

    def remember(report,attempt):
        for region in report["regions"]:
            for event in region["predicted"]:
                entry = dict(attempt=attempt,role=report["role"],window=region["window"],**event)
                ledger.setdefault(event["index"],[]).append(entry)
            for event in region["missed"]:
                entry = dict(attempt=attempt,role=report["role"],window=region["window"],
                             **event,status="unpredicted_confirmation")
                ledger.setdefault(event["index"],[]).append(entry)
        for event in report["uncovered_confirmed"]:
            entry = dict(attempt=attempt,role=report["role"],**event,status="outside_model_coverage")
            ledger.setdefault(event["index"],[]).append(entry)

    for trial in range(1,max_refinements+2):
        hypothesis = current.hypothesis
        predicted = hypothesis.predictions(items)
        seen.add(predicted)
        screen = evaluation(items,windows,hypothesis,"screen")
        remember(screen,trial)
        attempt = dict(number=trial,hypothesis=hypothesis.record(),
                       derivation=dict(f1=current.fit_f1,confirmed=current.fit_confirmed,
                                       missed=current.fit_missed,conflicts=current.fit_conflicts),
                       predicted_positions=sorted(predicted),screen=screen)
        history.append(attempt)
        if screen["passes"]:
            # The audit windows remain sealed until this choice. Their first
            # result closes the search, even on failure, to avoid fitting the audit.
            audit = evaluation(items,windows,hypothesis,"audit")
            remember(audit,trial)
            attempt["audit"]=audit
            if audit["passes"]:
                accepted = hypothesis
                attempt["decision"]="confirmed"
                termination="independently_confirmed"
            else:
                attempt["decision"]="rejected_by_sealed_audit"
                attempt["audit_signals"]=feedback(audit["regions"],hypothesis)
                termination="independent_audit_failed"
            break
        signals=feedback(screen["regions"],hypothesis)
        attempt["refinement_signals"]=signals
        if trial>max_refinements:
            attempt["decision"]="rejected_at_refinement_limit"
            termination="refinement_limit"
            break
        candidate=refine(items,windows,nominal,initial,current,signals,seen)
        if not candidate:
            attempt["decision"]="rejected_without_justified_alternative"
            break
        attempt["decision"]="refined"
        attempt["next_rationale"]=candidate.hypothesis.rationale
        current=candidate

    projected = accepted.predictions(items) if accepted else frozenset()
    checked=[]
    for i in sorted(projected):
        status,reason=items[i].verdict()
        event=dict(index=i,pts=str(items[i].pts),status=status,reason=reason)
        checked.append(event)
        ledger.setdefault(i,[]).append(dict(attempt=history[-1]["number"],role="content_gate",**event))
    confirmed=[e["index"] for e in checked if e["status"]==CONFIRMED]
    return dict(termination=termination,attempts=history,ledger=ledger,
                accepted=accepted.record() if accepted else None,
                confirmed_positions=confirmed,content_gate=checked,max_refinements=max_refinements)
