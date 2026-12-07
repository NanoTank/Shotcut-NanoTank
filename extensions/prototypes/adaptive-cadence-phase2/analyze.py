#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Analyze a local video and write an interpolation-independent Phase 2 plan."""
import argparse
import hashlib
import json
from pathlib import Path
import time

import cv2 as cv

from detect import classify
from observe import decode, probe
from plan import make_plan


def analyze(source, evidence=False):
    started = time.monotonic()
    cv.setNumThreads(1)
    before = source.stat()
    with source.open("rb") as stream:
        digest = hashlib.file_digest(stream, "sha256").hexdigest()
    pts, spans, unit, supported, audio, ordinal = probe(source)
    rows, nominal = decode(source, pts, unit, ordinal)
    classes, sections, holds, ablations, gaps = classify(rows, pts, nominal)
    plan = make_plan(pts, spans, unit, supported, audio, nominal, classes, sections, holds, gaps)
    after = source.stat()
    if (before.st_dev, before.st_ino, before.st_size, before.st_mtime_ns) != (
            after.st_dev, after.st_ino, after.st_size, after.st_mtime_ns):
        raise ValueError("Source changed during read-only analysis")
    plan.update(schema=1, algorithm="adaptive-cadence-phase2", source_sha256=digest, video_stream=ordinal,
                events=[dict(index=i, pts=str(t), **event) for i, (t,event) in enumerate(
                    zip(pts,classes,strict=True))],
                ablations=ablations, flow_pairs=sum("flow" in row for row in rows),
                structural_pairs=sum("ssim_delta" in row for row in rows),
                analysis_seconds=round(time.monotonic()-started, 4))
    if evidence:
        plan["evidence"] = rows
    return plan


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("plan", type=Path, help="New output JSON")
    parser.add_argument("--evidence", action="store_true", help="Include pair measurements for research")
    args = parser.parse_args()
    if not args.source.is_file() or args.plan.exists():
        parser.error("Provide a regular source file and a new output JSON")
    result = analyze(args.source, args.evidence)
    with args.plan.open("x", encoding="utf-8") as file:
        json.dump(result, file, allow_nan=False, separators=(",", ":"))
        file.write("\n")


if __name__ == "__main__":
    main()
