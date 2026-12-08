# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Statistical cadence hints shared by Shotcut and the offline diagnostics."""
from itertools import combinations

import numpy as np


MIN_PHASE_PAIRS = 3
MIN_CORRELATION = .25
MIN_CONTRAST = .20


def number(value):
    value = float(value)
    return round(value, 8) if np.isfinite(value) else None


def contrast(a, b):
    return (b - a) / (b + a) if b + a > 0 else 0.0


def luma_differences(gray):
    # Subtract as signed values to preserve the same absolute luma differences as absdiff.
    differences = np.subtract(gray[1:], gray[:-1], dtype=np.int16)
    np.abs(differences, out=differences)
    return differences.mean(axis=(1, 2)) / 255


def autocorrelation(values, lag):
    a, b = values[:-lag], values[lag:]
    if len(a) < 3:
        return None
    a, b = a - a.mean(), b - b.mean()
    scale = np.linalg.norm(a) * np.linalg.norm(b)
    return number(np.clip(np.dot(a, b) / scale, -1, 1)) if scale > 1e-12 else None


def phase_groups(values, indices, period):
    return [values[indices % period == phase] for phase in range(period)]


def phase_hints(groups, correlation, extra_patterns=()):
    period = len(groups)
    if min(map(len, groups)) < MIN_PHASE_PAIRS or correlation is None or correlation < MIN_CORRELATION:
        return [], []
    medians = [np.median(group) for group in groups]
    periodic, alternating = [], []
    low, second = sorted(range(period), key=medians.__getitem__)[:2]
    separation = contrast(medians[low], medians[second])
    if separation >= MIN_CONTRAST:
        periodic.append(dict(period=period, phase=low, contrast=number(separation),
                             autocorrelation=correlation, score=number(separation * correlation)))
    patterns = set(extra_patterns)
    if 3 <= period <= 12:
        patterns.update((a, b) for a, b in combinations(range(period), 2) if 2*(b-a) != period)
    for phases in sorted(patterns):
        highest_repeat = max(medians[i] for i in phases)
        lowest_original = min(medians[i] for i in range(period) if i not in phases)
        separation = contrast(highest_repeat, lowest_original)
        if separation >= MIN_CONTRAST:
            gaps = [b-a for a, b in zip(phases, (*phases[1:], phases[0]+period))]
            alternating.append(dict(period=period, phases=list(phases), gaps=gaps,
                                    contrast=number(separation), autocorrelation=correlation,
                                    score=number(separation * correlation)))
    return periodic, alternating
