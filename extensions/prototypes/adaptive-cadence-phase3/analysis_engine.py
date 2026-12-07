# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Read-only native analysis; fingerprints exclude the CLI and approval layer."""
from fractions import Fraction
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import time

import cv2 as cv

from artifacts import ANALYSIS, seal
from evidence import candidate_distances, collect, partition
from validate import process

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"adaptive-cadence-phase2"))
from detect import classify
from observe import RADIUS, decode, probe
from plan import source_grid


PHASE2 = "4cccf4605b90c64133ffe20983fff214df1568f6"
ALGORITHM = "adaptive-cadence-phase3-hypothesis"
ALGORITHM_VERSION = "1.1.0"
EVIDENCE_SCORE = "2 × confirmed / (2 × confirmed + contradicted + unexplained observations)"


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream,"sha256").hexdigest()


def algorithm_identity():
    here=Path(__file__).resolve().parent
    phase2=here.parent/"adaptive-cadence-phase2"
    source_hash=hashlib.sha256()
    for path in ([here/name for name in ("analysis_engine.py","evidence.py","hypothesis.py","derive.py",
                                         "refine.py","validate.py")]+
                 [phase2/name for name in ("observe.py","detect.py","plan.py")]):
        source_hash.update(path.name.encode("ascii")+bytes([0]))
        source_hash.update(path.read_bytes())
    version=subprocess.check_output(["ffprobe","-version"],text=True).splitlines()[0]
    return dict(name=ALGORITHM,version=ALGORITHM_VERSION,source_sha256=source_hash.hexdigest(),
                phase2_baseline=PHASE2,ffprobe=version,opencv=cv.__version__)


def analyze(source,max_refinements=3,*,stream_index=None,progress=None):
    timer=time.monotonic()
    cv.setNumThreads(1)
    cv.ocl.setUseOpenCL(False)
    if progress:
        progress(phase="verifying_source_hash")
    identity=digest(source)
    size=source.stat().st_size
    if progress:
        progress(phase="reading_native_timestamps")
    source_metadata = {}
    pts,spans,base,supported,audio,ordinal=probe(source,stream_index,native_metadata=source_metadata)
    if progress:
        progress(phase="verifying_frames",total_frames=len(pts))
    rows,nominal=decode(source,pts,base,ordinal,progress)
    if progress:
        progress(phase="verifying_hypotheses")
    classes,sections,holds,ablations,gaps=classify(rows,pts,nominal)
    items=collect(rows,classes,pts,nominal,holds)
    windows=partition(len(items),RADIUS)
    decode_seconds=time.monotonic()-timer
    hypotheses=process(items,windows,nominal,max_refinements)
    phase2=ablations["with_flow"]
    confirmed=hypotheses["confirmed_positions"]
    if progress:
        progress(phase="verifying_source_hash")
    if digest(source)!=identity or source.stat().st_size!=size:
        raise ValueError("Source changed during read-only analysis")
    timeline=dict(clock="rational_seconds",start_pts=str(pts[0]),
                  end_pts=str(pts[-1]+spans[-1]) if spans[-1] is not None else None,
                  time_base=str(base),format="cfr" if source_grid(pts,base,nominal) else "vfr",
                  nominal_interval=str(nominal),audio=audio,audio_action="preserve_input_clock")
    result=dict(source=dict(id=f"sha256:{identity}",sha256=identity,bytes=size,video_stream=ordinal),
                algorithm=algorithm_identity(),parameters=dict(max_refinements=max_refinements,
                    window_context_frames=RADIUS,minimum_confirmed_per_stage=3,
                    minimum_supported_windows=2,minimum_confirmation_share=.82,
                    minimum_coverage_share=.70),
                windows=[vars(w) for w in windows],observations=[o.record() for o in items],
                candidate_distances=candidate_distances(items,phase2),
                phase2_diagnostics=phase2,confirmed_by_hypothesis=confirmed,
                diagnostics_union=sorted(set(phase2)|set(confirmed)),
                phase2_motion_gap_diagnostics=gaps,hypothesis_search=hypotheses,
                native_timeline={**timeline,"frames":len(pts)},native_metadata=source_metadata,
                display_spans=[str(d) if d is not None else None for d in spans],
                supported_geometry=supported,phase2_classes=classes,phase2_local_context=sections,
                protected_hold_intervals=holds,
                processing=dict(evidence_seconds=round(decode_seconds,4),
                                total_seconds=round(time.monotonic()-timer,4)),
                score_definition=dict(formula=EVIDENCE_SCORE,
                    interpretation="descriptive evidence score; not a calibrated probability"))
    return seal(ANALYSIS,result)
