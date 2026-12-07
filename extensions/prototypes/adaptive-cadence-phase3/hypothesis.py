# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Cadence hypotheses on frame grids, motifs and native presentation clocks."""
from bisect import bisect_left
from dataclasses import dataclass
from fractions import Fraction


@dataclass(frozen=True)
class Model:
    family: str
    start: int
    stop: int
    origin: Fraction
    period: Fraction
    motif: tuple[int,...] = ()
    reason: str = ""

    @property
    def complexity(self):
        return {"integer":0,"fractional":1,"pattern":len(self.motif),"time":1}[self.family]

    def record(self):
        return dict(family=self.family,start_frame=self.start,stop_frame_exclusive=self.stop,
                    origin=str(self.origin),period=str(self.period),motif=list(self.motif),
                    clock="presentation_seconds" if self.family=="time" else "frame_index",
                    rationale=self.reason)

    def lattice(self,low,high,phase):
        first = (low-phase)//self.period
        t = phase+first*self.period
        while t<=high:
            if t>=low:
                yield t
            t+=self.period

    def predictions(self,items):
        if self.family=="time":
            pts = [item.pts for item in items]
            found = set()
            for t in self.lattice(pts[self.start]-self.period/5,pts[self.stop-1]+self.period/5,self.origin):
                right = bisect_left(pts,t,self.start,self.stop)
                options = [i for i in (right-1,right) if self.start<=i<self.stop]
                if not options:
                    continue
                i = min(options,key=lambda k: (abs(pts[k]-t),k))
                left_dt = pts[i]-pts[i-1] if i>0 else pts[i+1]-pts[i]
                right_dt = pts[i+1]-pts[i] if i+1<len(pts) else left_dt
                tolerance = min(self.period/6,(right_dt if t>pts[i] else left_dt)*Fraction(11,20))
                if i>0 and abs(pts[i]-t)<=tolerance:
                    found.add(i)
            return frozenset(found)
        offsets = [0]
        if self.motif:
            for delta in self.motif[:-1]:
                offsets.append(offsets[-1]+delta)
        projections = (round(t) for offset in offsets
                       for t in self.lattice(self.start-1,self.stop,self.origin+offset))
        return frozenset(i for i in projections if max(self.start,1)<=i<self.stop)


@dataclass(frozen=True)
class Hypothesis:
    models: tuple[Model,...]
    rationale: str

    def predictions(self,items):
        return frozenset().union(*(model.predictions(items) for model in self.models))

    @property
    def complexity(self):
        return sum(m.complexity for m in self.models)+2*(len(self.models)-1)

    def record(self):
        return dict(models=[model.record() for model in self.models],rationale=self.rationale,
                    complexity=self.complexity)
