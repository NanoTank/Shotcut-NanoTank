# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Immutable observations and separated partitions for cadence reasoning."""
from dataclasses import dataclass
from fractions import Fraction


CONFIRMED = "confirmed"
CONTRADICTED = "contradicted"
UNKNOWN = "unverifiable"


@dataclass(frozen=True)
class Observation:
    index: int
    pts: Fraction
    phase2_label: str
    phase2_confidence: float
    native_match: bool
    luma_difference: float | None
    local_ratio: float | None
    coarse_energy: float | None
    ssim_residual_ratio: float | None
    flow_px: float | None
    flow_ratio: float | None
    motion_context: float
    motion_before: float
    motion_after: float
    hold: bool
    cut: bool
    cut_nearby: bool

    def verdict(self):
        if self.hold:
            return UNKNOWN, "protected_hold"
        if self.cut_nearby:
            return UNKNOWN, "scene_boundary_context"
        moving = min(self.motion_before,self.motion_after)
        if self.native_match and moving>.24 and self.motion_context>.24:
            return CONFIRMED, "native_match_with_motion_on_both_sides"
        distinct = self.local_ratio is not None and self.local_ratio>.68
        if distinct and self.phase2_label in ("intact_original","suspected_motion_gap"):
            if not self.native_match and self.motion_context>.38 and (self.coarse_energy or 0.)>.45:
                return CONTRADICTED, "distinct_moving_original"
        if not self.native_match and moving>.20 and self.motion_context>.42:
            compact = (self.local_ratio is not None and self.local_ratio<.27
                       and self.ssim_residual_ratio is not None and self.ssim_residual_ratio<.32)
            stable_vectors = self.flow_ratio is not None and self.flow_ratio<.30
            close = self.coarse_energy is not None and self.coarse_energy<.28
            adaptive = self.phase2_label=="artificial_repeat" and self.phase2_confidence>=.92
            if compact and (close or stable_vectors or adaptive) and (
                    self.flow_ratio is None or self.flow_ratio<=.52):
                return CONFIRMED, "local_multiscale_similarity_with_motion_context"
        return UNKNOWN, "weak_spatial_or_motion_evidence"

    def record(self):
        status,reason = self.verdict()
        return dict(vars(self),pts=str(self.pts),content_verdict=status,content_reason=reason,
                    compression_uncertain=not self.native_match and status==UNKNOWN)


@dataclass(frozen=True)
class Window:
    number: int
    role: str
    start: int
    stop: int


def partition(count, radius=5):
    """Use disjoint regions, excluding each visual observation's context margin."""
    blocks = min(12,max(4,count//24))
    windows = []
    roles = ("derive","screen","derive","audit")
    for number in range(blocks):
        start,stop = count*number//blocks+radius,count*(number+1)//blocks-radius
        if stop-start>=4:
            windows.append(Window(number,roles[number%len(roles)],start,stop))
    return tuple(windows)


def collect(rows,classes,pts,nominal,holds):
    protected = {i for start,end in holds for i in range(start,end+1)}
    cuts = {i for i,row in enumerate(rows) if row["cut"]}
    nearby = {i for cut in cuts for i in range(max(0,cut-1),min(len(rows),cut+2))}
    items = []
    for i,(r,c,t) in enumerate(zip(rows,classes,pts,strict=True)):
        ref = r.get("flow_reference")
        ratio = r.get("flow")
        if i and ratio is not None and ref is not None and ref>.4:
            ratio = ratio*float(nominal/(t-pts[i-1]))/ref
        else:
            ratio = None
        items.append(Observation(i,t,c["label"],c["confidence"],r["native_match"],
                                 r.get("global_difference"),r.get("ratio"),r.get("energy"),
                                 r.get("ssim_ratio"),r.get("flow"),ratio,r.get("neighbors",0.),
                                 r.get("prev_delta",0.),r.get("next_delta",0.),
                                 i in protected,i in cuts,i in nearby))
    return tuple(items)


def candidates(items,windows,role,start=0,stop=None):
    if stop is None:
        stop=len(items)
    return tuple(tuple(i for i in range(max(start,w.start),min(stop,w.stop))
                       if items[i].verdict()[0]==CONFIRMED)
                 for w in windows if w.role==role and w.stop>start and w.start<stop)


def candidate_distances(items,indices):
    return [dict(previous=a,following=b,frames=b-a,seconds=str(items[b].pts-items[a].pts))
            for a,b in zip(indices,indices[1:])]
