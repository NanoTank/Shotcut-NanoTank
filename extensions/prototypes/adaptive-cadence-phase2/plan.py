# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Build a rational presentation plan. No pixels or audio packets are modified."""
from bisect import bisect_left
from fractions import Fraction
from itertools import groupby

from detect import ARTIFICIAL, CUT, NATURAL, ORIGINAL, UNKNOWN

AUTO_CONFIDENCE = .92


def source_grid(pts, unit, nominal):
    return len(pts)>1 and all(abs(t-pts[0]-i*nominal) <= unit
                              for i, t in enumerate(pts))


def original_rate(pts, classes, nominal, unit):
    """Offer original CFR only after an entire repeat lattice passes validation."""
    if not source_grid(pts, unit, nominal):
        return None
    samples = [i for i in range(1, len(pts)) if classes[i]["label"] in (ARTIFICIAL, ORIGINAL)]
    hits = {i for i in samples if classes[i]["label"] == ARTIFICIAL}
    if len(hits)<8 or not samples or pts[max(hits)]-pts[min(hits)] < 24*nominal:
        return None
    # Test acquisition grids only in this optional model. Include exact
    # rational standards and locally plausible repeat-density ratios.
    rates = {Fraction(x) for x in (24, 25, 30, 50, 60)}
    rates.update(Fraction(x,1001) for x in (24000,30000,60000))
    rates.update(Fraction(period-1,period)/nominal for period in range(2, 13))
    tested = []
    for rate in sorted(rates):
        step = 1/rate
        if not nominal < step <= 3*nominal:
            continue
        best = None
        for offset in range(-8, 9):
            phase = pts[0] + step*offset/16
            repeat = set()
            for i in samples:
                # Model a nearest-PTS assignment. This is validated as a
                # candidate, and is never the default for unmodelled sources.
                current = (pts[i]+nominal/2-phase)//step
                previous = (pts[i-1]+nominal/2-phase)//step
                if current == previous:
                    repeat.add(i)
            common = len(repeat & hits)
            precision = common/max(1, len(repeat))
            recall = common/len(hits)
            score = 2*common/(len(hits)+len(repeat))
            result = (score, precision, recall, -abs(offset), phase)
            best = max(result, best) if best is not None else result
        tested.append((best, rate))
    if not tested:
        return None
    tested.sort(reverse=True)
    (score, precision, recall, _, origin), rate = tested[0]
    runner_up = tested[1][0][0] if len(tested)>1 else 0
    if precision < .94 or recall < .96 or score-runner_up < .025:
        return None
    return dict(rate=rate, origin=origin, precision=precision, recall=recall,
                score=score, competing_score=runner_up)


def estimates(pts, nominal, classes, model):
    result = []
    for i, t in enumerate(pts):
        before = (t-pts[i-1])/2 if i else nominal/2
        after = (pts[i+1]-t)/2 if i+1<len(pts) else nominal/2
        guess, basis = t, "native_pts_with_unknown_acquisition_offset"
        if model is not None and classes[i]["label"] in (ORIGINAL, ARTIFICIAL):
            step = 1/model["rate"]
            k = (t + nominal/2 - model["origin"])//step
            guess = model["origin"] + step*k
            before, after, basis = step/16, step/16, "qualified_cfr_model"
        elif i and classes[i]["label"] == ARTIFICIAL:
            result.append(dict(result[-1], basis="repeat_of_previous_acquisition_estimate"))
            continue
        result.append(dict(estimate=str(guess), search_interval=[str(guess-before),
                         str(guess+after)], basis=basis))
    return result


def repeat_groups(classes):
    indices = [i for i, c in enumerate(classes) if c["label"] == ARTIFICIAL]
    return [[i for _, i in group] for _, group in groupby(enumerate(indices), lambda x:x[1]-x[0])]


def bracket_allowed(left, right, forbidden, cuts, pts, nominal):
    return (0 <= left < right < len(pts)
            and forbidden.isdisjoint(range(left,right+1))
            and cuts.isdisjoint(range(left+1,right+1))
            and pts[right]-pts[left] <= max(4*nominal, Fraction(1, 8)))


def request(target, left, right, pts, decisions):
    return dict(target_pts=str(target), action="interpolate", left=left, right=right,
                left_source_pts=str(pts[left]), right_source_pts=str(pts[right]),
                left_pts=str(pts[left]), right_pts=str(pts[right]),
                anchor_clock="native_presentation",
                alpha=str((target-pts[left])/(pts[right]-pts[left])),
                confidence=min(decisions[i]["confidence"] for i in range(left+1, right)))


def use_estimated_anchors(job, times, model):
    if model is None or any(times[i]["basis"] != "qualified_cfr_model" for i in (job["left"], job["right"])):
        return
    a, b = (Fraction(times[i]["estimate"]) for i in (job["left"], job["right"]))
    target = Fraction(job["target_pts"])
    if a < target < b:
        job.update(left_pts=str(a), right_pts=str(b), alpha=str((target-a)/(b-a)),
                   anchor_clock="qualified_cfr_estimate", confidence=min(job["confidence"],model["score"]))


def alternate_grid(model, pts, end, anchors, forbidden, cuts):
    """Describe the optional CFR output on the same clip clock and endpoints."""
    rate, origin = model["rate"], model["origin"]
    step = 1/rate
    # Select a grid origin in the first source presentation cell. The
    # output clock itself starts at the source start, with no audio offset.
    model_times = {i: origin+step*((pts[i]+(pts[1]-pts[0])/2-origin)//step)
                   for i in anchors if i not in forbidden}
    if not model_times:
        return None
    by_time = {}
    for i, time in model_times.items():
        by_time.setdefault(time, []).append(i)
    slots = []
    t = pts[0]
    while t < end:
        model_time = origin + step * round((t-origin)/step)
        options = by_time.get(model_time, [])
        # Preserve the frame displayed on the native timeline inside a
        # protected interval and at every cut.
        visible = max(0, bisect_left(pts, t)-1)
        if visible+1 < len(pts) and pts[visible+1] == t:
            visible += 1
        if visible in forbidden or visible in cuts:
            action, source = "keep_protected", visible
        elif len(options)==1 and not any(
                i in cuts or i in forbidden
                for i in range(min(visible, options[0])+1,max(visible, options[0])+1)):
            action, source = "use_anchor", options[0]
        else:
            action, source = "review", visible
        slots.append(dict(target_pts=str(t), duration=str(min(step, end-t)),
                          action=action, source=source))
        t += step
    result = {k: str(v) if isinstance(v, Fraction) else v for k,v in model.items()}
    result.update(slots=slots, confidence=model["score"], endpoint_policy="clip_last_display_span")
    return result


def make_plan(pts, spans, base, supported, audio, nominal, classes, sections, holds, gaps):
    cuts = {i for i, c in enumerate(classes) if c["label"] == CUT}
    protected = {i for a,b in holds for i in range(a,b+1)}
    proposal = {}
    for group in repeat_groups(classes):
        left, right = group[0]-1, group[-1]+1
        if (min(classes[i]["confidence"] for i in group) >= AUTO_CONFIDENCE
                and bracket_allowed(left, right, protected, cuts, pts, nominal)
                and classes[left]["label"] in (ORIGINAL, CUT)
                and classes[right]["label"] not in (ARTIFICIAL, NATURAL, CUT, UNKNOWN)):
            for i in group:
                proposal[i] = request(pts[i], left, right, pts, classes)
    reasons = []
    if not supported or spans[-1] is None:
        status = "review"
        reasons.append("unsupported_geometry_or_undetermined_video_end")
    elif len(proposal)>=3 and pts[max(proposal)]-pts[min(proposal)] >= 8*nominal:
        status = "qualified_plan"
        reasons.append("multiple_separated_high_confidence_repeats_with_safe_anchors")
    elif proposal or any(c["label"]==ARTIFICIAL for c in classes) or gaps:
        status = "review"
        reasons.append("insufficient_independent_actionable_evidence")
    else:
        status = "no_repair"
        reasons.append("no_actionable_repeat_evidence")
    end = pts[-1]+spans[-1] if spans[-1] is not None else None
    model = original_rate(pts, classes, nominal, base) if status == "qualified_plan" else None
    anchor_times = estimates(pts, nominal, classes, model)
    selected = proposal if status == "qualified_plan" else {}
    for job in selected.values():
        use_estimated_anchors(job, anchor_times, model)
    slots = [dict(target_pts=str(t), duration=str(d) if d is not None else None,
                  **({k:v for k,v in selected[i].items() if k != "target_pts"}
                     if i in selected else dict(action="keep", source=i)))
             for i, (t,d) in enumerate(zip(pts,spans,strict=True))]
    keep = [i for i in range(len(pts)) if i not in selected]
    alt = alternate_grid(model, pts, end, keep, protected, cuts) if model is not None else None
    return dict(
        timeline=dict(clock="rational_seconds", start_pts=str(pts[0]), end_pts=str(end) if end else None,
                      time_base=str(base), format="cfr" if source_grid(pts,base,nominal) else "vfr",
                      nominal_interval=str(nominal), audio=audio, audio_action="preserve_input_clock"),
        qualification=dict(status=status, reasons=reasons, safe_proposals=sorted(proposal),
                           interpolation_slots=sorted(selected)),
        original_timing=anchor_times, interpolation=list(selected.values()), slots=slots,
        retained_original_indices=keep, scene_cut_indices=sorted(cuts),
        protected_holds=[dict(first=a,last=b,start_pts=str(pts[a]),
                              end_pts=str(pts[b]+spans[b]) if spans[b] is not None else None,
                              confidence=.9) for a,b in holds],
        suspected_motion_gaps=gaps, motion_gap_intervals=[
            dict(index=i, after_pts=str(pts[i-1]), before_pts=str(pts[i]),
                 confidence=classes[i]["confidence"]) for i in gaps],
        local_cadences=sections, optional_original_cfr=alt)
