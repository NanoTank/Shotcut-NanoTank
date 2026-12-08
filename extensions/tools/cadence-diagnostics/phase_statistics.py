# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Relative phase comparisons on scalar pair differences."""
import numpy as np

from cadence_statistics import autocorrelation, contrast, number, phase_groups, phase_hints


def ratio(a, b):
    return number(a / b) if b > 0 else None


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


def analyze(pairs, manual_period):
    values = np.asarray([row["luma_difference_normalized"] for row in pairs])
    if not len(values):
        return None
    indices = np.asarray([row["frame"] for row in pairs])
    edges = np.histogram_bin_edges(values, bins=10)
    lags = {lag: autocorrelation(values, lag) for lag in range(1, max(24, manual_period or 0) + 1)}
    comparisons, hints, alternating = [], [], []
    for period in sorted(set(range(2, 13)) | ({manual_period} if manual_period else set())):
        groups = phase_groups(values, indices, period)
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
        periodic, motifs = phase_hints(groups, correlation)
        hints.extend(periodic)
        alternating.extend(motifs)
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
