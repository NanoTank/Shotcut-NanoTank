# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Relative phase comparisons on scalar pair differences."""
from itertools import combinations

import numpy as np


def number(value):
    value = float(value)
    return round(value, 8) if np.isfinite(value) else None


def ratio(a, b):
    return number(a / b) if b > 0 else None


def contrast(a, b):
    return (b - a) / (b + a) if b + a > 0 else 0.0


def distribution(values, edges):
    counts, _ = np.histogram(values, bins=edges)
    result = {"count": len(values), "histogram": counts.tolist()}
    if not len(values):
        return result
    quantiles = np.quantile(values, [0, .1, .25, .5, .75, .9, 1])
    names = ("minimum", "p10", "p25", "median", "p75", "p90", "maximum")
    result.update(zip(names, map(number, quantiles)))
    result.update(mean=number(values.mean()), standard_deviation=number(values.std()))
    return result


def autocorrelation(values, lag):
    a, b = values[:-lag], values[lag:]
    if len(a) < 3:
        return None
    a, b = a - a.mean(), b - b.mean()
    scale = np.linalg.norm(a) * np.linalg.norm(b)
    return number(np.clip(np.dot(a, b) / scale, -1, 1)) if scale > 1e-12 else None


def analyze(pairs, manual_period):
    values = np.asarray([row["luma_difference_normalized"] for row in pairs])
    if not len(values):
        return None
    indices = np.asarray([row["frame"] for row in pairs])
    edges = np.histogram_bin_edges(values, bins=10)
    lags = {lag: autocorrelation(values, lag) for lag in range(1, max(24, manual_period or 0) + 1)}
    comparisons, hints, alternating = [], [], []
    for period in sorted(set(range(2, 13)) | ({manual_period} if manual_period else set())):
        groups = [values[indices % period == phase] for phase in range(period)]
        phases = []
        for phase, group in enumerate(groups):
            remainder = values[indices % period != phase]
            row = dict(phase=phase, **distribution(group, edges))
            if len(group) and len(remainder):
                typical = np.median(remainder)
                row["median_ratio_to_other_phases"] = ratio(np.median(group), typical)
                row["median_contrast_to_other_phases"] = number(contrast(np.median(group), typical))
            phases.append(row)
        correlation = lags[period]
        comparisons.append(dict(period=period, autocorrelation=correlation, phases=phases))
        if min(map(len, groups)) < 3 or correlation is None or correlation < .25:
            continue
        medians = [np.median(group) for group in groups]
        # The lowest phase must stand out from every other phase.
        ranked = sorted(range(period), key=medians.__getitem__)
        low, second = ranked[:2]
        separation = contrast(medians[low], medians[second])
        if separation >= .20:
            hints.append(dict(period=period, phase=low, contrast=number(separation),
                              autocorrelation=correlation, score=number(separation * correlation)))
        if not 3 <= period <= 12:
            continue
        for first, last in combinations(range(period), 2):
            gaps = (last - first, period - last + first)
            if gaps[0] == gaps[1]:
                continue
            other = min(medians[i] for i in range(period) if i not in (first, last))
            separation = contrast(max(medians[first], medians[last]), other)
            if separation >= .20:
                alternating.append(dict(period=period, phases=[first, last], gaps=list(gaps),
                                        contrast=number(separation), autocorrelation=correlation,
                                        score=number(separation * correlation)))
    return dict(
        histogram_edges=list(map(number, edges)),
        overall=distribution(values, edges),
        autocorrelation=[dict(lag=k, coefficient=v) for k, v in lags.items()],
        phase_comparisons=comparisons,
        periodic_hints=sorted(hints, key=lambda row: (-row["score"], row["period"])),
        alternating_gap_hints=sorted(alternating, key=lambda row: (-row["score"], row["period"])),
    )


def shared_hints(samples):
    """Compare periodic evidence across windows without assuming a shared phase origin."""
    result = {}
    for kind in ("periodic_hints", "alternating_gap_hints"):
        evidence = {}
        for sample in samples:
            candidates = {}
            for hint in sample["statistics"][kind]:
                gaps = tuple(sorted(hint.get("gaps", ())))
                key = hint["period"], gaps
                candidates[key] = max(candidates.get(key, 0), hint["score"])
            for key, score in candidates.items():
                evidence.setdefault(key, []).append(score)
        rows = []
        for (period, gaps), scores in evidence.items():
            row = dict(period=period, samples_with_hint=len(scores), mean_score=number(np.mean(scores)))
            if gaps:
                row["gaps"] = list(gaps)
            rows.append(row)
        result[kind] = sorted(rows, key=lambda row: (-row["samples_with_hint"], -row["mean_score"], row["period"]))
    return result
