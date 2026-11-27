# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Shotcut worker adapter for the standalone cadence measurements."""
from fractions import Fraction
import json
from pathlib import Path
import time

from analyze import cv, decode, evaluate

CONTAINERS = {"matroska", "webm", "avi", "nut", "mov", "mp4"}
MARKS = {"visual", "predicted", "conflict", "likely", "ambiguous"}


def inspect(a, work, identity, tool_ids, worker):
    started = time.monotonic()
    source = Path(a.input)
    info = worker.probe(source, a, work)
    if not CONTAINERS.intersection(info["format"]["format_name"].split(",")):
        raise ValueError("Nur eigenständige lokale MKV-, WebM-, AVI-, NUT- und MOV/MP4-Dateien.")
    video = next((s for s in info["streams"] if s["index"] == a.stream
                  and s["codec_type"] == "video"
                  and not s.get("disposition", {}).get("attached_pic")), None)
    if video is None:
        raise ValueError("Original-Videostream nicht gefunden.")
    source_rate = video.get("avg_frame_rate", "0/0")
    key = [identity, a.stream, tool_ids, cv.__version__,
           *[worker.digest(Path(__file__).with_name(name)) for name in ("analyze.py", "cadence.py")]]
    cache = Path(a.adaptive_cache)
    stored = json.loads(cache.read_text()) if cache.is_file() else {}
    if stored.get("key") == key:
        measurement = stored["rows"]
        worker.event(progress=90, status="Lokale Bewegungsmessung aus Cache geladen.")
    else:
        estimate = int(video.get("nb_frames") or 0)
        if not estimate and source_rate != "0/0":
            estimate = int(float(info["format"].get("duration", 0)) * Fraction(source_rate))
        worker.event(progress=5 if estimate else -1, status="Originalframes und Bewegung messen…")

        def progress(frames):
            worker.event(progress=min(88, 5 + int(frames * 83 / estimate)) if estimate else -1)

        cv.setNumThreads(1)
        measurement, _ = decode(source, video, 320, "lk", ffmpeg=a.ffmpeg, env=a.env,
                                on_frame=progress)
        if worker.digest(source) != identity:
            raise ValueError("Originaldatei während der Analyse geändert.")
        worker.atomic_json(cache, dict(key=key, rows=measurement))
    worker.event(progress=92, status="Kadenzhypothesen bewerten…")
    sections, _, varied, visual, predicted = evaluate(measurement, a.max_period, source_rate)
    origin = measurement[0]["timestamp"]
    marks = [dict(frame=r["frame"], timestamp=r["timestamp"], classification=r["classification"],
                  reason=r["reason"], section=r["section"], evidence=r["duplicate_evidence"])
             for r in measurement if r["classification"] in MARKS]
    period = phases = None
    if len(sections) == 1 and not varied:
        section = sections[0]
        period, phases = section["period"], section["phases"]
        # The exact-match test in the legacy worker additionally checks every
        # retained and removed frame and all timing/format/audio prerequisites.
        expected = [i for i in range(len(measurement)) if i % period in phases]
        observed = [r["frame"] for r in marks if r["classification"] == "visual"
                    and r["evidence"] == "native_checksum_match"]
        checksums = [r["frame"] for r in measurement if r["checksum_repeat"]]
        missing_interior = set(expected) - set(observed)
        if (len(measurement) % period or len(measurement) < 8 * period or 0 in phases
                or expected != checksums or len(observed) != visual or predicted
                or any(7 <= i < len(measurement)-7 for i in missing_interior)):
            period = phases = None
    return dict(method="adaptive", video=video, streams=info["streams"], reported_rate=source_rate,
                source_sha256=identity, frames=len(measurement), origin=origin,
                visual=visual, predicted=predicted, sections=sections, marks=marks,
                uncertain=sum(r["classification"] in {"likely", "ambiguous"} for r in marks),
                conflicts=sum(r["classification"] == "conflict" for r in marks),
                analysis_seconds=time.monotonic() - started, reused=stored.get("key") == key,
                repair_pattern=dict(period=period, phases=phases) if period else None)


def checked_plan(adaptive, report, frames):
    pattern = adaptive["repair_pattern"]
    if not pattern or not report["technical_eligible"]:
        raise ValueError("Adaptive CFR-Reparatur gesperrt. " + " ".join(report["hard_problems"]))
    period, phases = pattern["period"], pattern["phases"]
    dropped = [i for i in range(len(frames)) if i % period in phases]
    exact = [f["index"] for f in frames if f["exact_duplicate"]]
    if len(frames) != adaptive["frames"] or exact != dropped:
        raise ValueError("Die native SHA-256-Prüfung bestätigt die adaptiven Entscheidungen nicht.")
    keep = period - len(phases)
    rate = Fraction(report["grid_rate"])
    output_rate = rate * Fraction(keep, period)
    selected = [i for i in range(len(frames)) if i % period not in phases]
    # Uniform CFR regeneration must stay within the legacy worker's certified
    # maximum temporal displacement, even for arbitrary-length patterns.
    tick = Fraction(report["video"]["time_base"])
    if any(abs(Fraction(i) / output_rate - Fraction(frames[j]["pts"])) > 1/rate + tick
           for i, j in enumerate(selected)):
        raise ValueError("Die erkannte Kadenz würde Originalbilder zu weit zeitlich verschieben.")
    return dict(report, eligible=True, selected=selected,
                pattern=dict(period=period, duplicate_phases=phases, keep=keep,
                             output_rate=str(output_rate)))
