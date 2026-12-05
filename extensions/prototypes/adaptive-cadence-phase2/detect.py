# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Conservative repeat classes and separate evidence for temporal discontinuity."""
from collections import Counter
from fractions import Fraction
from statistics import median

ARTIFICIAL = "artificial_repeat"
NATURAL = "natural_repeat"
MISSING = "suspected_motion_gap"
CUT = "scene_cut"
ORIGINAL = "intact_original"
UNKNOWN = "ambiguous"


def quiet(row):
    return not row["cut"] and (row["native_match"] or row["exact"] or row.get("energy", 1) < .54)


def holds(rows, pts):
    """Protect consecutive quiet transitions as possible authored hold intervals."""
    intervals = []
    i = 1
    while i < len(rows):
        if not quiet(rows[i]):
            i += 1
            continue
        first = i
        while i < len(rows) and quiet(rows[i]):
            i += 1
        if i-first >= 3 and pts[i-1]-pts[first-1] >= Fraction(9, 100):
            intervals.append((first-1, i-1))
    return intervals


def motion_ratio(row, i, pts, nominal):
    reference, flow = row.get("flow_reference"), row.get("flow")
    if flow is None or reference is None or reference < .4:
        return None
    return flow * float(nominal / (pts[i]-pts[i-1])) / reference


def evidence(rows, pts, nominal, hold_ranges):
    protected = {i for start, stop in hold_ranges for i in range(start, stop+1)}
    modes = {key: set() for key in ("luminance", "multiscale", "ssim_pair", "flow_pair",
                                    "multiscale_ssim", "with_flow", "with_cadence")}
    classes = []
    for i, row in enumerate(rows):
        native = row["native_match"]
        ratio = row.get("ratio", 1.0)
        neighbors = row.get("neighbors", 0.0)
        steps = (row.get("prev_delta", 0.), row.get("next_delta", 0.))
        step_context = max(steps)
        structural = row.get("ssim_ratio", 1.0)
        near_exact = ratio < .13 and structural < .12 and row.get("energy", 1) < .26
        distinct_both_sides = (native or near_exact) and min(steps) > .27 and neighbors > .26
        flow_ratio = motion_ratio(row, i, pts, nominal) if i else None
        if i and not row["cut"] and (row["global_difference"] < .055 or row.get("raw_ratio", 1) < .28):
            modes["luminance"].add(i)
        if row["cut"]:
            classes.append(dict(label=CUT, confidence=.99, evidence="large_luma_and_histogram_change"))
        elif i in protected:
            classes.append(dict(label=NATURAL, confidence=.9, evidence="sustained_low_motion"))
        elif i == 0:
            classes.append(dict(label=ORIGINAL, confidence=1., evidence="initial_anchor"))
        elif not distinct_both_sides and (neighbors < .42 or step_context < .45 * neighbors):
            label = UNKNOWN if quiet(row) or ratio < .64 else ORIGINAL
            classes.append(dict(label=label, confidence=.54 if label==UNKNOWN else .8,
                                evidence="weak_or_one_sided_motion"))
        else:
            exact = native or row["exact"]
            if exact or ratio < .42:
                modes["multiscale"].add(i)
            if exact or structural < .48:
                modes["ssim_pair"].add(i)
            if exact or (flow_ratio is not None and flow_ratio < .24):
                modes["flow_pair"].add(i)
            has_moving_flanks = min(steps) > min(.30, .20 * neighbors)
            repeat = exact or near_exact or (ratio < .42 and structural < .48 and has_moving_flanks)
            if repeat:
                modes["multiscale_ssim"].add(i)
            # If repeat-like pixels nevertheless move consistently in multiple
            # tracks, local motion can veto the pair comparison. Conversely,
            # close-to-stationary tracks rescue some compressed pairs.
            veto = not exact and flow_ratio is not None and flow_ratio > .54
            rescued = (flow_ratio is not None and flow_ratio < .24 and ratio < .60 and
                       structural < .60 and has_moving_flanks and row.get("tracks", 0)>=8)
            if (repeat and not veto) or rescued:
                modes["with_flow"].add(i)
                confidence = .99 if native else .97 if exact else .94 if repeat else .89
                classes.append(dict(label=ARTIFICIAL, confidence=confidence,
                                    evidence="native_match" if native else "multiscale_and_local_motion",
                                    flow_ratio=flow_ratio))
            elif ratio < .73 or quiet(row):
                classes.append(dict(label=UNKNOWN, confidence=.55,
                                    evidence="conflicting_pair_or_motion_evidence", flow_ratio=flow_ratio))
            else:
                classes.append(dict(label=ORIGINAL, confidence=.9, evidence="distinct_content"))
    return classes, protected, modes


def cadences(classes, pts, nominal, repeats):
    """Find locally supported recurrent spacing without requiring it for detection."""
    if len(repeats) < 3:
        return []
    cuts = {i for i, event in enumerate(classes) if event["label"] == CUT}
    sections = []
    # Repeat spacing is evaluated as time, with cell-sized jitter tolerance.
    # Split on opposing intervals, cut boundaries and isolated outliers.
    points = sorted(repeats)
    start = 0
    while start+2 < len(points):
        first, second = points[start:start+2]
        gap = pts[second]-pts[first]
        last = start+1
        while last+1 < len(points):
            a, b = points[last:last+2]
            if abs((pts[b]-pts[a])-gap)>nominal/5 or any(a<cut<=b for cut in cuts):
                break
            last += 1
        if last-start >= 2 and gap <= nominal*14 and not any(first<cut<=second for cut in cuts):
            sequence = points[start:last+1]
            sections.append(dict(first=sequence[0], last=sequence[-1], events=sequence,
                                 first_pts=str(pts[sequence[0]]), last_pts=str(pts[sequence[-1]]),
                                 interval=str((pts[sequence[-1]]-pts[sequence[0]])/(len(sequence)-1)),
                                 confidence=min(.96, .65+.04*len(sequence))))
        start = max(start+1, last if last>start+1 else start+1)
    return sections


def classify(rows, pts, nominal):
    hold_ranges = holds(rows, pts)
    choices, protected, ablations = evidence(rows, pts, nominal, hold_ranges)
    sections = cadences(choices, pts, nominal, ablations["with_flow"])
    expected = set(ablations["with_flow"])
    for section in sections:
        # A local cadence can promote ambiguous positions in the ablation,
        # without making this proposal actionable.
        period = Fraction(section["interval"])
        for i in range(section["first"], section["last"]+1):
            offset = pts[i]-pts[section["first"]]
            if abs(offset-round(offset/period)*period) <= nominal/5:
                if choices[i]["label"] == UNKNOWN:
                    expected.add(i)
    ablations["with_cadence"] = expected

    motion_gaps = []
    for i, row in enumerate(rows[1:], 1):
        if i in protected or choices[i]["label"] in (ARTIFICIAL, CUT):
            continue
        interval = pts[i]-pts[i-1]
        local = [r.get("energy", 0.) for j, r in enumerate(rows[max(1, i-4):i+5], max(1, i-4))
                 if j != i and choices[j]["label"] == ORIGINAL]
        benchmark = median(local) if local else 0.
        energy = row.get("energy", 0.)
        preceded = choices[i-1]["label"] in (ARTIFICIAL, UNKNOWN)
        if (preceded and energy > max(.85, 1.44*benchmark)) or (
                interval > nominal * Fraction(17, 10) and energy > max(1., 1.42*benchmark)):
            choices[i] = dict(label=MISSING, confidence=.74, evidence="large_step_after_hold_or_pts_gap")
            motion_gaps.append(i)
    return choices, sections, hold_ranges, {k: sorted(v) for k,v in ablations.items()}, motion_gaps
