# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Derive a small ranked model pool from derivation windows alone."""
from collections import Counter
from dataclasses import dataclass
from fractions import Fraction
from statistics import median

from evidence import CONFIRMED, CONTRADICTED, candidates
from hypothesis import Hypothesis, Model


@dataclass(frozen=True)
class Ranked:
    hypothesis: Hypothesis
    fit_f1: float
    fit_confirmed: int
    fit_missed: int
    fit_conflicts: int

    @property
    def preference(self):
        return self.fit_f1-.022*self.hypothesis.complexity


def fit_stats(hypothesis,items,domain,positives,negatives):
    predicted = hypothesis.predictions(items) & domain
    hits = len(predicted & positives)
    conflicts = len(predicted & negatives)
    missed = len(positives-predicted)
    score = 2*hits/max(1,2*hits+conflicts+missed)
    return Ranked(hypothesis,score,hits,missed,conflicts)


def adjacent(groups):
    return [tuple(b-a for a,b in zip(g,g[1:])) for g in groups]


def integer_models(gaps,anchors,start,stop):
    common = Counter(g for run in gaps for g in run if 2<=g<=150)
    periods = dict(common.most_common(9))
    # A missing visually reliable event produces multiples of a shorter
    # period. Offer divisors only when supported by another observed gap.
    for d,count in common.most_common(6):
        for factor in (2,3,4):
            q,r = divmod(d,factor)
            if not r and q>=2 and sum(n for g,n in common.items() if not g%q)>=max(3,count+1):
                periods.setdefault(q,0)
    for p,support in periods.items():
        phases = Counter(i%p for i in anchors)
        for phase,_ in phases.most_common(3):
            yield Model("integer",start,stop,Fraction(phase),Fraction(p),
                        reason="dominant_frame_gap" if support else "observed_gap_multiples")


def phase_estimates(anchors,period):
    residues = Counter(Fraction(i)%period for i in anchors)
    bounds = sorted({(x+d)%period for x in residues for d in (-Fraction(1,2),Fraction(1,2))})
    circular = [*bounds,bounds[0]+period]
    phases = [((a+b)/2)%period for a,b in zip(circular,circular[1:])]

    def support(phase):
        return sum(n for t,n in residues.items() if
                   min((phase-t)%period,(t-phase)%period)<Fraction(1,2))

    return sorted(phases,key=lambda phase:(-support(phase),phase.denominator,phase))[:5]


def drift_models(gaps,anchors,start,stop):
    common = Counter(g for run in gaps for g in run if 2<=g<=150)
    for p,support in common.most_common(3):
        if support<4 or len({i%p for i in anchors})<2:
            continue
        # Follow phase increments between neighboring derivation anchors.
        # Each rounded frame bounds the latent lattice by half a frame.
        # Intersect the slope constraints across separated observed anchors;
        # this resolves a slow drift absent from any single fit window.
        ordinal = [0]
        for x,y in zip(anchors,anchors[1:]):
            ordinal.append(ordinal[-1]+round(Fraction(y-x,p)))
        # Bound quadratic work on long clips without changing the observation ledger.
        stride = max(1,len(anchors)//48)
        sampled = list(zip(anchors[::stride],ordinal[::stride]))
        bounds = [(Fraction(y-x-1,j-i),Fraction(y-x+1,j-i))
                  for n,(x,i) in enumerate(sampled) for y,j in sampled[n+1:] if j-i>=4]
        slopes = Counter()
        for trim in (0, len(bounds)//20):
            if bounds:
                lo = sorted((a for a,_ in bounds),reverse=True)[trim]
                hi = sorted(b for _,b in bounds)[trim]
                if lo<hi:
                    for part in (1,2,3):
                        rate=(lo*(4-part)+hi*part)/4
                        if rate.denominator>1 and abs(rate-p)<=Fraction(1,8):
                            slopes[rate]+=len(anchors)
        for a in anchors[:6]:
            for b in anchors[-6:]:
                count = round(Fraction(b-a,p))
                for k in (count-1,count,count+1):
                    if k>=12:
                        for correction in (-1,0,1):
                            rate = Fraction(b-a+correction,k).limit_denominator(240)
                            if rate.denominator>1 and abs(rate-p)<=Fraction(1,8):
                                slopes[rate]+=1
        for period,_ in slopes.most_common(10):
            for phase in phase_estimates(anchors,period):
                yield Model("fractional",start,stop,phase,period,
                            reason="gradual_phase_drift_across_separated_derivation_windows")


def fractional_models(gaps,anchors,start,stop):
    counts = Counter(g for run in gaps for g in run if 2<=g<=150)
    neighboring = [(k,counts[k]+counts[k+1]) for k,_ in counts.most_common(6) if counts[k+1]]
    periods = Counter()
    for lower,_ in neighboring:
        for run in gaps:
            for i in range(len(run)):
                span = []
                for gap in run[i:i+10]:
                    if gap not in (lower,lower+1):
                        break
                    span.append(gap)
                    if len(span)>=3 and min(span)!=max(span):
                        periods[Fraction(sum(span),len(span)).limit_denominator(12)] += len(span)-2
    # Long spans resolve small fractional drift. Derive the number of cycles
    # from the mean of contiguous observed runs, with one missed-cycle margin.
    for approximate,_ in periods.most_common(5):
        for a in anchors[:4]:
            for b in anchors[-4:]:
                count = round((b-a)/approximate)
                for k in (count-1,count,count+1):
                    if k>=8:
                        value = Fraction(b-a,k).limit_denominator(12)
                        if value.denominator>1 and abs(value-approximate)<Fraction(1,5):
                            periods[value] += 1
    for p,_ in periods.most_common(12):
        if p.denominator==1:
            continue
        for phase in phase_estimates(anchors,p):
            yield Model("fractional",start,stop,phase,p,reason="adjacent_gap_lengths_with_cumulative_drift")


def motif_models(gaps,anchors,start,stop):
    motifs = Counter()
    for run in gaps:
        local = Counter()
        for size in (2,3,4):
            for i in range(len(run)-size+1):
                segment = run[i:i+size]
                if min(segment)==max(segment) or max(segment)>30:
                    continue
                if size==4 and segment[:2]==segment[2:]:
                    continue
                canon = min(segment[k:]+segment[:k] for k in range(size))
                local[canon]+=1
        for motif,count in local.items():
            motifs[motif]+=1+(count>len(motif))
    for motif,support in motifs.most_common(10):
        if support<2:
            continue
        p = sum(motif)
        phases = Counter((i-sum(motif[:j]))%p for i in anchors for j in range(len(motif)))
        for phase,_ in phases.most_common(4):
            yield Model("pattern",start,stop,Fraction(phase),Fraction(p),motif,
                        "recurring_unequal_gaps_in_derivation_windows")


def time_models(items,groups,anchors,start,stop,nominal):
    if max((b.pts-a.pts for a,b in zip(items[start:stop],items[start+1:stop])),
           default=nominal)-min((b.pts-a.pts for a,b in zip(items[start:stop],items[start+1:stop])),
                                default=nominal) < nominal*Fraction(1,12):
        return
    times = [items[i].pts for i in anchors]
    intervals = [items[b].pts-items[a].pts for group in groups for a,b in zip(group,group[1:])
                 if b-a<=150 and items[b].pts-items[a].pts>nominal*Fraction(3,2)]
    if not intervals:
        return
    cells = Counter(round(d/(nominal/3)) for d in intervals)
    periods = Counter()
    for cell,_ in cells.most_common(4):
        members=[d for d in intervals if abs(d-cell*nominal/3)<nominal*Fraction(7,12)]
        rough = median(members)
        periods[rough]+=len(members)
        for a in times[:6]:
            for b in times[-6:]:
                delta = b-a
                k = round(delta/rough)
                for cycles in (k-1,k,k+1):
                    if cycles>=5:
                        p = (delta/cycles).limit_denominator(24000)
                        if abs(p-rough)<rough/8:
                            periods[p]+=1
    best = periods.most_common(18)
    reference = times[0]
    for period,_ in best:
        offsets = [t-period*round((t-reference)/period) for t in times]
        center = median(offsets)
        for shift in (-nominal/8,Fraction(0),nominal/8):
            yield Model("time",start,stop,center+shift,period,
                        reason="stable_elapsed_pts_across_irregular_frame_steps")


def derive(items,windows,nominal,start=0,stop=None):
    if stop is None:
        stop=len(items)
    groups=candidates(items,windows,"derive",start,stop)
    anchors=tuple(sorted({i for g in groups for i in g}))
    if len(anchors)<5 or sum(bool(g) for g in groups)<2:
        return []
    gaps=adjacent(groups)
    domain={i for w in windows if w.role=="derive"
              for i in range(max(start,w.start),min(stop,w.stop))}
    positives=set(anchors)
    negatives={i for i in domain if items[i].verdict()[0]==CONTRADICTED}
    models=(*integer_models(gaps,anchors,start,stop),*fractional_models(gaps,anchors,start,stop),
            *drift_models(gaps,anchors,start,stop),*motif_models(gaps,anchors,start,stop),*time_models(items,groups,anchors,start,stop,nominal))
    choices = [fit_stats(Hypothesis((m,),m.reason),items,domain,positives,negatives) for m in set(models)]
    choices = [r for r in choices if r.fit_confirmed>=4 and r.fit_f1>=.47]
    choices.sort(key=lambda r:(-r.preference,-r.fit_confirmed,r.fit_conflicts,
                               r.hypothesis.models[0].family,r.hypothesis.models[0].period,
                               r.hypothesis.models[0].origin,r.hypothesis.models[0].motif,
                               r.hypothesis.rationale))
    return choices
