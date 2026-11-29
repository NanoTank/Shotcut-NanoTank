# Copyright (C) 2026 NanoTank.
# SPDX-License-Identifier: GPL-3.0-or-later
"""Visual evidence and local cadence fitting in decoded presentation order."""
from collections import Counter

import numpy as np

CONTRARY = {"regular", "stop_hint"}
POSITIVE = {"anchor", "likely"}


def score(rows):
    boundaries = [-1, *(i for i, r in enumerate(rows) if r["cut"]), len(rows)]
    for begin, end in zip(boundaries, boundaries[1:]):
        for i in range(begin + 1, end):
            r = rows[i]
            sides = [
                sorted(rows[j]["motion"] for j in indices)
                for indices in (range(max(begin + 1, i - 7), i),
                                range(i + 1, min(end, i + 8)))
            ]
            context = min((a[int(.70 * (len(a) - 1))] if a else 0) for a in sides)
            ratio = r["motion"] / max(context, .12)
            local = r["local_difference"] / max(r["neighbor_difference"], .35)
            neighbors = [
                max((rows[j] for j in indices), key=lambda row: row["motion"], default=None)
                for indices in (range(max(begin + 1, i-4), i),
                                range(i+1, min(end, i+5)))
            ]
            a, b = neighbors
            continuity = None
            if a and b and min(a["coherence"], b["coherence"]) > .55:
                continuity = np.cos(np.deg2rad(a["direction"] - b["direction"]))
            r.update(relative=round(ratio, 4), context=round(context, 4),
                     direction_agreement=round(float(continuity), 3) if continuity is not None else None)
            if i == 0:
                kind, why = "start", "No preceding frame"
            elif context < .65 and r["motion"] < .45:
                kind, why = "quiet", "Insufficient surrounding motion"
            elif continuity is not None and continuity < .35 and ratio < .45:
                kind, why = "ambiguous", "Low motion near a direction change"
            elif (r["checksum_repeat"] and ratio < .18 or
                  ratio < .15 and local < .29 and r["motion"] < .30):
                kind, why = "anchor", "Image repeat with motion on both sides"
            elif ratio < .42 and local < .65 and r["motion"] < .85:
                kind, why = "likely", "Local motion and image change both fall"
            elif ratio < .65 and local < .85:
                kind, why = "ambiguous", "Weak image and motion evidence"
            else:
                kind, why = "regular", "Image change or motion supports a distinct frame"
            r.update(candidate=kind, classification=kind, reason=why)
    for r in rows:
        if r["cut"]:
            r.update(candidate="cut", classification="cut", relative=None, context=0, direction_agreement=None,
                     reason="Abrupt image and histogram change")

    # A natural stop can include a brief nonzero-motion transition inside
    # a quantized plateau. Evaluate the shoulders of the complete run.
    low = {"anchor", "likely", "quiet", "ambiguous"}
    n = len(rows)
    i = 1
    while i < n:
        if rows[i]["candidate"] not in low:
            i += 1
            continue
        j = i + 1
        while j < n and rows[j]["candidate"] in low:
            j += 1
        if j - i >= 5 and all(r["motion"] < .45 for r in rows[i:j]):
            for r in rows[i:j]:
                r.update(candidate="quiet", classification="quiet",
                         reason="Sustained low motion or freeze, intent unknown", freeze=j-i)
        elif i >= 6 and j + 5 < n:
            before = [r["motion"] for r in rows[i-6:i]]
            after = [r["motion"] for r in rows[j:j+6]]
            decelerates = sorted(before[-3:])[1] < .63 * max(before[:3])
            accelerates = sorted(after[:3])[1] < .63 * max(after[3:])
            run = rows[i:j]
            repeats = [k for k, r in enumerate(run) if r["checksum_repeat"]]
            partial_step = len(repeats) >= 2 and any(
                .20 < r["relative"] < .65 and r["motion"] >= .45
                for r in run[repeats[0]+1:repeats[-1]])
            if (decelerates and accelerates) or (partial_step and (decelerates or accelerates)):
                for r in rows[i:j]:
                    r.update(candidate="stop_hint", classification="ambiguous",
                             reason="Gradual deceleration and acceleration suggest a natural stop")
        i = j


def slots(begin, end, period, phase):
    return range(begin + (phase - begin) % period, end, period)


def hypotheses(rows, start, max_period):
    # Search at most eight candidate cycles around each unclaimed anchor.
    end = min(len(rows), start + 8 * max_period + 1)
    anchors = [i for i in range(start, end) if rows[i]["candidate"] == "anchor"]
    best = None
    earliest = None
    for first in anchors:
        if earliest is not None and first - earliest > min(4 * max_period, -6 * best[1]):
            break
        choices = set()
        for t in (i - first for i in anchors if 0 < i-first <= 2 * max_period):
            # A two-cycle lag may reveal a missed first repeat.
            choices.add(t)
            if t % 2 == 0:
                choices.add(t // 2)
        for period in choices:
            if not 2 <= period <= max_period:
                continue
            primary = range(first, min(end, first + 7 * period), period)
            kinds = [rows[i]["candidate"] for i in primary]
            if kinds.count("anchor") < 3 or sum(k in CONTRARY for k in kinds) > 1:
                continue
            span = primary[-1] + 1
            local = [i for i in anchors if first <= i < span]
            phase_counts = Counter(i % period for i in local)
            phases = {p for p, count in phase_counts.items() if count >= 3}
            for p in list(phases):
                expected = [rows[i]["candidate"] for i in slots(first, span, period, p)]
                if sum(k in CONTRARY for k in expected) > 1:
                    phases.remove(p)
            if first % period not in phases or len(phases) == period:
                continue
            if earliest is not None and earliest % period not in phases:
                continue
            hits = sum(i % period in phases for i in local)
            misses = sum(rows[i]["candidate"] in CONTRARY for p in phases
                         for i in slots(first, span, period, p))
            quality = (hits / len(local) - misses / max(hits, 1)
                       + .012 * min(hits, 8) - .035 * len(phases))
            proposal = (quality, -period, first, sorted(phases))
            if best is None or proposal > best:
                best = proposal
                if earliest is None:
                    earliest = first
    return best


def fit(rows, max_period):
    sections = []
    cursor = 1
    while cursor < len(rows):
        proposal = hypotheses(rows, cursor, max_period)
        if not proposal:
            next_cursor = cursor + 4 * max_period
            if next_cursor + 4 * max_period >= len(rows):
                break
            cursor = next_cursor
            continue
        _, negative_period, seed, phases = proposal
        period = -negative_period
        lower = 1 if not sections else sections[-1]["end"] + 1

        def walk(indices):
            accepted = []
            contradictions = 0
            last = seed
            for i in indices:
                if abs(i - last) > 8 * period:
                    break
                kind = rows[i]["candidate"]
                if i % period not in phases:
                    continue
                if kind in POSITIVE:
                    accepted.append(i)
                    last = i
                    contradictions = max(0, contradictions - 1)
                elif kind in CONTRARY:
                    contradictions += 1
                    if contradictions == 2:
                        break
            return accepted

        confirmed = (walk(range(seed - 1, lower - 1, -1)) +
                     walk(range(seed, len(rows))))
        begin, end = min(confirmed), max(confirmed)
        # Refine by accepting a secondary phase only with independent strong
        # support and very little measured contradictory motion.
        for phase, hits in Counter(i % period for i in range(begin, end + 1)
                                   if rows[i]["candidate"] == "anchor").items():
            if phase in phases or hits < 3 or len(phases) + 1 == period:
                continue
            kinds = [rows[i]["candidate"] for i in range(begin, end + 1)
                     if i % period == phase]
            if sum(k in CONTRARY for k in kinds) <= .15 * hits:
                phases.append(phase)
        phase_set = set(phases)
        for divisor in range(2, period):
            if period % divisor:
                continue
            reduced = {p % divisor for p in phases}
            extra = {p for p in range(period) if p % divisor in reduced} - phase_set
            observations = [[rows[i]["candidate"] for i in slots(begin, end + 1, period, p)]
                            for p in extra]
            if all(kinds.count("anchor") >= 2 and
                   not CONTRARY.intersection(kinds) for kinds in observations):
                phases = list(reduced)
                period = divisor
                break
        phases.sort()
        expected = [i for i in range(begin, end + 1) if i % period in phases]
        support = Counter(rows[i]["candidate"] for i in expected)
        section = dict(id=len(sections) + 1, start=begin, end=end, period=period,
                       phases=phases, duplicates_per_period=len(phases),
                       evidence=round(sum(support[k] for k in POSITIVE) /
                                      max(1, len(expected) - support["quiet"]), 3),
                       observations=dict(support))
        sections.append(section)
        for i in range(begin, end + 1):
            rows[i]["section"] = section["id"]
        for i in expected:
            r = rows[i]
            r["expected_duplicate"] = True
            kind = r["candidate"]
            if kind in POSITIVE:
                r.update(classification="visual", reason=r["reason"] + "; phase supported")
            elif kind in {"quiet", "ambiguous"}:
                r.update(classification="predicted", reason=r["reason"] + "; bracketed cadence")
            else:
                r.update(classification="conflict", reason=r["reason"] + "; rejects expected phase")
        cursor = end + 1
    for r in rows:
        if r["classification"] == "anchor":
            r["classification"] = "visual"
        if r["classification"] == "visual":
            r["duplicate_evidence"] = "native_checksum_match" if r["checksum_repeat"] else "near_repeat"
        elif r["classification"] == "predicted":
            r["duplicate_evidence"] = "cadence_only"
        else:
            r["duplicate_evidence"] = None
    return sections
