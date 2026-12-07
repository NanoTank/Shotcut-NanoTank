# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Explain held-out contradictions and propose a justified next model."""
from bisect import bisect_left
from collections import Counter

from derive import derive, fit_stats
from evidence import CONFIRMED, CONTRADICTED
from hypothesis import Hypothesis


def in_models(hypothesis,index):
    return any(m.start<=index<m.stop for m in hypothesis.models)


def inspect_windows(items,windows,hypothesis,which):
    predicted = hypothesis.predictions(items)
    records = []
    for window in windows:
        if window.role!=which:
            continue
        indices = [i for i in range(window.start,window.stop) if in_models(hypothesis,i)]
        if not indices:
            continue
        tested = []
        missed = []
        for i in indices:
            observation = items[i]
            status,reason = observation.verdict()
            if i in predicted:
                tested.append(dict(index=i,pts=str(observation.pts),status=status,
                                   image_verdict=status,reason=reason))
            elif status==CONFIRMED:
                missed.append(i)
        contradicted = [r for r in tested if r["image_verdict"]==CONTRADICTED]
        offsets = Counter()
        for row in contradicted:
            i = row["index"]
            alternatives = [j for j in missed if 0<abs(i-j)<=3]
            if alternatives:
                j = min(alternatives,key=lambda x:(abs(x-i),x))
                row["near_confirmed_position"] = j
                row["near_offset_frames"] = j-i
                offsets[j-i]+=1
        if offsets:
            shift,count = offsets.most_common(1)[0]
            if count>=2 and count*2>=len(contradicted):
                for row in contradicted:
                    if row.get("near_offset_frames")==shift:
                        row.update(status="phase_displacement",
                                   reason="repeated_nearby_confirmations_with_same_signed_offset")
        confirmed = sum(r["image_verdict"]==CONFIRMED for r in tested)
        records.append(dict(window=window.number,start=indices[0],stop=indices[-1]+1,
                            predicted=tested,missed=[dict(index=i,pts=str(items[i].pts)) for i in missed],
                            confirmed=confirmed,raw_conflicts=len(contradicted)))
    mixed = any(r["confirmed"]>=2 and r["confirmed"]>=2*r["raw_conflicts"] for r in records)
    for group in records:
        if mixed and group["raw_conflicts"]>=2 and group["raw_conflicts"]>group["confirmed"]:
            group["change_suspected"]=True
            for row in group["predicted"]:
                if row["status"]==CONTRADICTED:
                    row.update(status="suspected_local_change",
                               reason="contradictions_concentrate_in_this_window")
    return records


def feedback(records,hypothesis):
    explanations = []
    shifted = [r.get("near_offset_frames") for w in records for r in w["predicted"]
               if r.get("near_offset_frames") is not None]
    if any(w.get("change_suspected") for w in records) or sum(
            r["status"]=="phase_displacement" for w in records for r in w["predicted"])>=2:
        explanations.append("localized_conflicts_or_phase_shift")
    if len(shifted)>=2 and sum(abs(x)==1 for x in shifted)>=2:
        explanations.append("one_frame_residuals_suggest_fraction_or_gap_pattern")
        earlier=sum(x==-1 for x in shifted)
        later=sum(x==1 for x in shifted)
        if max(earlier,later)*3>=2*len(shifted):
            explanations.append("prefer_earlier_fit_projection" if earlier>later
                                else "prefer_later_fit_projection")
    for group in records:
        expected = sorted(r["index"] for r in group["predicted"] if r["status"]==CONFIRMED)
        occupied = {r["index"]:r for r in group["predicted"]}
        if any(a<i<b and row["image_verdict"]!=CONFIRMED
               for a,b in zip(expected,expected[1:]) for i,row in occupied.items()):
            explanations.append("expected_slot_missing_between_confirmations")
            break
    if sum(len(w["missed"]) for w in records)>=2:
        explanations.append("observations_outside_predicted_lattice")
    if any(m.family=="time" for m in hypothesis.models):
        explanations.append("reconsider_frame_positions_against_elapsed_pts")
    return explanations


def split_models(items,windows,nominal,pool):
    # Candidate boundaries belong to the geometry of the derivation windows
    # or the independently observed scene structure. No held-out event time
    # is used to locate the split or estimate its phase.
    fit = [w for w in windows if w.role=="derive"]
    cuts = {i for i,o in enumerate(items) if o.cut and any(w.start<=i<w.stop for w in fit)}
    cuts.update((a.stop+b.start)//2 for a,b in zip(fit,fit[1:]))
    cuts.add(len(items)//2)
    domain = {i for w in fit for i in range(w.start,w.stop)}
    positives = {i for i in domain if items[i].verdict()[0]==CONFIRMED}
    negatives = {i for i in domain if items[i].verdict()[0]==CONTRADICTED}
    standard = pool[0].fit_f1 if pool else 0.
    ranked = []
    for cut in sorted(cuts):
        guard = 5
        a,b = cut-guard,cut+guard
        if a<70 or len(items)-b<70:
            continue
        left,right = derive(items,windows,nominal,0,a),derive(items,windows,nominal,b,len(items))
        if not left or not right:
            continue
        x,y = left[0].hypothesis.models[0],right[0].hypothesis.models[0]
        if (x.family,x.period,x.origin%x.period,x.motif)==(y.family,y.period,y.origin%y.period,y.motif):
            continue
        pair = Hypothesis((x,y),"separate_fit_windows_support_local_change_with_boundary_guard")
        fit_result = fit_stats(pair,items,domain,positives,negatives)
        if fit_result.fit_f1>=standard+.10:
            ranked.append(fit_result)
    return sorted(ranked,key=lambda r:(-r.preference,-r.fit_confirmed,r.hypothesis.models[0].stop))


def refine(items,windows,nominal,initial,previous,signals,seen):
    pool = list(initial)
    if "localized_conflicts_or_phase_shift" in signals:
        pool = split_models(items,windows,nominal,initial)+pool

    def priority(candidate):
        model = candidate.hypothesis.models[0]
        if len(candidate.hypothesis.models)>1:
            return 0
        if "one_frame_residuals_suggest_fraction_or_gap_pattern" in signals:
            if model.family in ("fractional","pattern"):
                return 1
        if "expected_slot_missing_between_confirmations" in signals:
            if model.reason=="observed_gap_multiples":
                return 1
        if "observations_outside_predicted_lattice" in signals and model.family=="time":
            return 1
        return 2

    predicted = previous.hypothesis.predictions(items)
    candidates = []
    direction = (-1 if "prefer_earlier_fit_projection" in signals
                 else 1 if "prefer_later_fit_projection" in signals else 0)

    def agreement(alternative):
        if not direction:
            return 0
        ordered=sorted(alternative)
        offsets=[]
        for i in predicted:
            j=bisect_left(ordered,i)
            nearby=[ordered[k]-i for k in (j-1,j) if 0<=k<len(ordered) and abs(ordered[k]-i)<=2]
            if nearby:
                offsets.append(min(nearby,key=abs))
        return direction*sum(offsets)/max(1,len(offsets))

    for candidate in pool:
        alternative = candidate.hypothesis.predictions(items)
        # Rephrasing the same set of predictions adds no evidence.
        if alternative in seen or len(alternative^predicted)<max(2,len(predicted)//24):
            continue
        if candidate.fit_f1<max(.49,previous.fit_f1-.18) or not signals:
            continue
        candidates.append((candidate,agreement(alternative)))
    if not candidates:
        return None
    return min(candidates,key=lambda item:(priority(item[0]),-item[1],-item[0].preference,
                                           -item[0].fit_confirmed,item[0].fit_conflicts))[0]
