# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Fit and test the Phase-3 cadence families on sparse native time windows."""
from dataclasses import dataclass, replace
from fractions import Fraction
from itertools import accumulate
from statistics import median

from derive import (adjacent, drift_models, fractional_models, integer_models, motif_models,
                    phase_estimates, time_models)
from evidence import CONFIRMED, CONTRADICTED
from hypothesis import Model


def raster(sample, stream):
    rate = stream.raster_rate
    positions = tuple(round((t-stream.start)*rate) for t in sample.pts)
    tolerance = min(Fraction(1, 4)/rate, stream.time_base/2 + Fraction(1, 1000000))
    if (all(abs(stamp-stream.start-n/rate) <= tolerance for stamp, n in zip(sample.pts, positions))
            and all(b-a == 1 for a, b in zip(positions, positions[1:]))):
        return positions
    return None


def candidate(model):
    # A short repeating sequence of rounded rational gaps has an equivalent, more legible motif.
    size = model.period.denominator
    if model.family == "fractional" and 2 <= size <= 4:
        steps = [round(model.origin+k*model.period) for k in range(2*size+1)]
        gaps = tuple(b-a for a, b in zip(steps, steps[1:]))
        if gaps[:size] == gaps[size:] and len(set(gaps)) > 1:
            return Model("pattern", 0, 1, Fraction(steps[0] % sum(gaps[:size])),
                         Fraction(sum(gaps[:size])), gaps[:size], model.reason)
    return replace(model, origin=model.origin % model.period)


def predicted(model, sample, stream):
    if len(sample.pts) < 3:
        return set()
    if model.family == "time":
        return set(replace(model, start=0, stop=len(sample.pts)).predictions(sample.observations))
    positions = raster(sample, stream)
    if not positions:
        return set()
    phases = [model.origin+offset for offset in (0, *accumulate(model.motif[:-1]))]
    return {i for i, index in enumerate(positions) if any(
        round(phase + model.period*round((index-phase)/model.period)) == index for phase in phases)}


@dataclass(frozen=True)
class Forecast:
    first: Model
    second: Model | None = None
    transition: tuple[Fraction, Fraction] | None = None

    def model_at(self, sample):
        if self.transition is None or sample.end <= self.transition[0]:
            return self.first
        if sample.pts and sample.pts[0] >= self.transition[1]:
            return self.second
        return None

    def record(self):
        result = dict(models=[model_record(m) for m in (self.first, self.second) if m is not None])
        if self.transition:
            result["unresolved_transition_pts"] = [str(t) for t in self.transition]
        return result


def model_record(model):
    return dict(family=model.family, clock="native_seconds" if model.family == "time" else "pts_frame_grid",
                period=str(model.period), phase=str(model.origin), gaps=list(model.motif),
                rationale=model.reason)


def assess(forecast, sample, stream):
    model = forecast.model_at(sample)
    positions = predicted(model, sample, stream) if model else set()
    positions -= {0, len(sample.pts)-1}  # The neighboring image context is missing at the boundaries.
    positive = {i for i, row in enumerate(sample.observations) if row.verdict()[0] == CONFIRMED}
    negative = {i for i in positions if sample.observations[i].verdict()[0] == CONTRADICTED}
    hit, missed, unknown = positive & positions, positive-positions, positions-positive-negative
    hits, conflicts, misses = len(hit), len(negative), len(missed)
    precision = hits/max(1, hits+conflicts)
    coverage = hits/max(1, hits+misses)
    supported = hits >= 3 and precision >= .82 and coverage >= .70 and hits >= len(positions)/2
    disagrees = (conflicts >= 2 and precision < .82) or (misses >= 2 and coverage < .70)
    # A sampled change of clock can challenge a globally projected CFR-grid cadence.
    off_grid = model is not None and model.family != "time" and len(sample.pts) >= 8 and raster(sample,stream) is None
    return dict(sample=sample.number, first_pts=str(sample.pts[0]), model=model_record(model) if model else None,
                confirmed=hits, contradicted=conflicts, missed=misses, unverifiable=len(unknown),
                confirmation_share=round(precision, 4), observed_repeat_coverage=round(coverage, 4),
                supported=supported, contradicts=disagrees or off_grid,
                status="off_frame_grid" if off_grid else "unresolved_transition" if model is None else "checked",
                confirmed_pts=[str(sample.pts[i]) for i in sorted(hit)],
                contradicted_pts=[str(sample.pts[i]) for i in sorted(negative)],
                missed_pts=[str(sample.pts[i]) for i in sorted(missed)])


def numbers(samples, stream):
    grids = [raster(sample, stream) for sample in samples]
    if any(grid is None for grid in grids):
        return ()
    return tuple(tuple(n for n, row in zip(grid, sample.observations) if row.verdict()[0] == CONFIRMED)
                 for grid, sample in zip(grids, samples))


def frame_models(groups, stream):
    anchors = sorted({n for group in groups for n in group})
    if len(anchors) < 4:
        return
    gaps = adjacent(groups)
    yield from integer_models(gaps, anchors, 0, 1)
    yield from motif_models(gaps, anchors, 0, 1)
    yield from fractional_models(gaps, anchors, 0, 1)
    if len(groups) > 1:
        yield from drift_models(gaps, anchors, 0, 1)
    # Broadcast conversions can drift too slowly for an isolated window to reveal the period.
    # Offer these rates only if their gaps are consistent with actual neighboring repeats.
    for original in (Fraction(24), Fraction(24000, 1001), Fraction(25), Fraction(30), Fraction(30000, 1001)):
        output = stream.raster_rate
        if not output/2 <= original < output:
            continue
        period = output/(output-original)
        distances = [gap for group in gaps for gap in group]
        if 2 <= period <= 150 and period.denominator > 1 and sum(
                abs(gap-period) < 1 for gap in distances) >= max(3, .75*len(distances)):
            for phase in phase_estimates(anchors, period):
                yield Model("fractional", 0, 1, phase, period, reason="observed_gaps_on_common_rate_grid")


def time_candidates(samples):
    groups = []
    for sample in samples:
        rows = sample.observations
        if len(rows) < 8:
            continue
        stamps = tuple(b-a for a, b in zip(sample.pts, sample.pts[1:]))
        nominal = median(stamps)
        if max(stamps)-min(stamps) < nominal/12:
            continue
        group = tuple(i for i, row in enumerate(rows) if row.verdict()[0] == CONFIRMED)
        if len(group) < 4:
            continue
        yield from time_models(rows, (group,), group, 0, len(rows), nominal)
        groups.append(tuple(rows[i].pts for i in group))
    if len(groups) < 2:
        return
    distances = [b-a for group in groups for a, b in zip(group, group[1:])]
    typical = median(distances)
    if typical <= 0:
        return
    anchors = sorted({t for group in groups for t in group})
    # Use distant observations only to refine supported local spacings. Try neighboring cycle counts.
    for first in anchors[:4]:
        for last in anchors[-4:]:
            span = last-first
            cycles = round(span/typical)
            for k in (cycles-1, cycles, cycles+1):
                if k >= 4:
                    period = (span/k).limit_denominator(24000)
                    if abs(period-typical) < typical/8:
                        origin = median(t-period*round((t-first)/period) for t in anchors)
                        yield Model("time", 0, 1, origin, period, reason="observed_pts_spacing_across_windows")


def manual_models(gaps):
    period = sum(gaps)
    motif = gaps if len(gaps) > 1 else ()
    family = "pattern" if motif else "integer"
    return (Model(family, 0, 1, Fraction(phase), Fraction(period), motif, "requested_unknown_phase")
            for phase in range(period))


def fit(samples, stream, manual=(), *, tick=lambda: None):
    if manual:
        generated = manual_models(manual)
    else:
        generated = (*frame_models(numbers(samples, stream), stream), *time_candidates(samples))
    # Deduplicate the same forecast across reasons and derivation windows.
    choices = {}
    for item in generated:
        model = replace(candidate(item), start=0, stop=1)
        key = (model.family, model.period, model.origin, model.motif)
        if key not in choices or model.reason == "observed_gaps_on_common_rate_grid":
            choices[key] = model
    ranked = []
    for model in choices.values():
        tick()
        forecast = Forecast(model)
        scores = [assess(forecast, sample, stream) for sample in samples]
        hits, conflicts, missed = (sum(row[field] for row in scores) for field in ("confirmed", "contradicted", "missed"))
        if hits >= 3 and any(row["supported"] for row in scores):
            score = 2*hits/max(1, 2*hits+conflicts+missed) - .022*model.complexity
            container_rate_fit = model.reason == "observed_gaps_on_common_rate_grid"
            ranked.append((-score, -hits, conflicts, not container_rate_fit, model.family,
                           model.period, model.origin, model.motif, forecast))
    return [row[-1] for row in sorted(ranked, key=lambda row: row[:-1])]


def refine(samples, stream, prior, *, tick=lambda: None):
    ordered = sorted(samples, key=lambda sample: sample.start)
    for alternative in fit(ordered, stream, tick=tick):
        if alternative != prior and all(not assess(alternative, sample, stream)["contradicts"]
                                        for sample in ordered):
            return alternative
    # Bound a possible change using independent fits on each side of an observed conflict.
    splits = []
    for split in range(1, len(ordered)):
        left, right = ordered[:split], ordered[split:]
        boundary = left[-1].end, right[0].pts[0]
        if boundary[0] >= boundary[1]:
            continue
        left_fits, right_fits = fit(left, stream, tick=tick), fit(right, stream, tick=tick)
        if not left_fits or not right_fits:
            continue
        a, b = left_fits[0].first, right_fits[0].first
        if (a.family, a.origin, a.period, a.motif) == (b.family, b.origin, b.period, b.motif):
            continue
        forecast = Forecast(a, b, boundary)
        checks = [assess(forecast, sample, stream) for sample in ordered]
        if all(check["supported"] for check in checks):
            counts = {k: sum(check[k] for check in checks) for k in ("confirmed", "contradicted", "missed")}
            hits = counts["confirmed"]
            score = 2*hits/(2*hits + counts["contradicted"] + counts["missed"])
            splits.append((score-.022*(a.complexity+b.complexity), -boundary[1]+boundary[0], forecast))
    return max(splits, key=lambda row: row[:2])[-1] if splits else None
