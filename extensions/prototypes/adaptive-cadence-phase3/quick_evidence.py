# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Conservative pair evidence from a bounded presentation window."""
from dataclasses import dataclass
from fractions import Fraction
from pathlib import Path
from statistics import median
import sys

import cv2 as cv
import numpy as np

from evidence import CONFIRMED, Observation

sys.path.insert(0, str(Path(__file__).resolve().parents[1]/"adaptive-cadence-phase2"))
from observe import HEIGHT, WIDTH, RADIUS, image, local_rows, pair


@dataclass(frozen=True)
class SampleObservation(Observation):
    compression_residual: bool

    def verdict(self):
        if self.compression_residual and not self.hold and not self.cut_nearby:
            return CONFIRMED, "small_residual_between_distinct_motion_steps"
        return super().verdict()


@dataclass(frozen=True)
class Sample:
    number: int
    role: str
    start: Fraction
    pts: tuple[Fraction, ...]
    observations: tuple[SampleObservation, ...]
    decoded: int
    preroll: int
    seconds: float
    expensive_pairs: int

    @property
    def end(self):
        return self.pts[-1] if self.pts else self.start

    def record(self):
        return dict(sample=self.number, role=self.role, requested_start=str(self.start),
                    first_pts=str(self.pts[0]) if self.pts else None,
                    last_pts=str(self.end) if self.pts else None, decoded_frames=self.decoded,
                    preroll_frames=self.preroll, evaluated_frames=len(self.observations),
                    structural_comparisons=self.expensive_pairs, decode_seconds=round(self.seconds, 3))


def observe(frames, number, role, start, update):
    pts, images = frames.pts, frames.gray
    native = [False] + [a == b for a, b in zip(frames.checksums, frames.checksums[1:])]
    differences = [0.]
    cuts = [False]
    # The most active tiles keep motion on a small object from being averaged out.
    energies = [0.]
    for i, (a, b) in enumerate(zip(images, images[1:]), 1):
        delta = cv.absdiff(a, b)
        cells = cv.resize(delta.astype(np.float32), (15, 8), interpolation=cv.INTER_AREA).ravel()
        differences.append(float(delta.mean()))
        energies.append(float(np.partition(cells, -8)[-8:].mean()))
        if differences[i] > 20:
            hists = [cv.calcHist([frame], [0], None, [32], [0, 256]) for frame in (a, b)]
            cuts.append(cv.compareHist(*hists, cv.HISTCMP_BHATTACHARYYA) > .27)
        else:
            cuts.append(False)
        native[i] = native[i] and energies[i] == 0.
    dense = None
    nominal = median([b-a for a, b in zip(pts, pts[1:])]) if len(pts) > 1 else Fraction(1, 30)
    rows = []
    expensive = 0
    for i, stamp in enumerate(pts):
        left = energies[max(1, i-RADIUS):i]
        right = energies[i+1:i+RADIUS+1]
        # Both sides of a candidate must contain separate motion evidence.
        before, after = max(left, default=0.), max(right, default=0.)
        motion = min(before, after)
        hold = (i == 0 or i == len(pts)-1 or
                (energies[i] < .24 and (energies[i-1] < .24 and i > 1 or energies[i+1] < .24)))
        cut_nearby = any(cuts[max(0, i-2):i+3])
        ratio = energies[i]/max(.05, motion)
        cheap_match = motion >= 2. and energies[i] <= .85 and ratio <= .055
        structural_ratio = flow = flow_ratio = None
        if not (native[i] or cheap_match or hold or cut_nearby) and motion > .42 and ratio < .37:
            # The full Phase-2 observations run only where the cheap comparison is ambiguous.
            if dense is None:
                reduced = [image(cv.resize(frame, (WIDTH, HEIGHT), interpolation=cv.INTER_AREA))
                           for frame in images]
                dense = [(j, f, pair(reduced[j-1], f) if j else None) for j, f in enumerate(reduced)]
            first = max(0, i-RADIUS)
            metrics = local_rows(dense[first:i+RADIUS+1], i-first, pts, nominal)
            expensive += 1
            structural_ratio = metrics.get("ssim_ratio")
            flow = metrics.get("flow")
            reference = metrics.get("flow_reference")
            if flow is not None and reference and reference > .4:
                flow_ratio = flow/reference
            ratio = metrics.get("ratio", ratio)
            cheap_match = (motion >= 2. and energies[i] <= 1.8 and ratio <= .09 and
                           structural_ratio is not None and structural_ratio <= .08 and
                           (flow_ratio is None or flow_ratio <= .25))
        # The Phase-3 verdict uses the local energy and context to distinguish a clear original.
        label = "intact_original" if ratio > .68 else "unclassified"
        rows.append(SampleObservation(i, stamp, label, 0., native[i], differences[i], ratio,
                                energies[i], structural_ratio, flow, flow_ratio, motion, before,
                                after, hold, cuts[i], cut_nearby, not native[i] and cheap_match))
        update(len(rows))
    return Sample(number, role, start, pts, tuple(rows), frames.decoded, frames.preroll,
                  frames.seconds, expensive)
