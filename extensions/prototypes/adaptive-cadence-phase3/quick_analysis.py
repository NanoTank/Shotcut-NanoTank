# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Read-only, hypothesis-driven preliminary diagnosis from independent video samples."""
import argparse
from fractions import Fraction
from itertools import accumulate
import json
import os
from pathlib import Path
import signal
import subprocess
import sys
import tempfile
import time

import numpy as np

from artifacts import require_new
from quick_decode import MediaError, decode, probe, signature
from cadence_statistics import (MIN_PHASE_PAIRS, autocorrelation, luma_differences, number,
                                phase_groups, phase_hints)


FORMAT = "nanotank.cadence.quick-diagnosis"
INITIAL_FRAMES = 240
CHECK_FRAMES = 120
AUTO_PERIODS = tuple(range(2, 13))
MIN_MOTION = .05 / 255  # 90th-percentile mean luma difference, in normalized 8-bit levels.
MAX_ATTEMPTS = 3
REQUIRED_CHECKS = 2


class Progress:
    def __init__(self, sink):
        self.sink = sink
        self.started = time.monotonic()
        self.last = float("-inf")
        self.state = dict(hypothesis=None, samples_completed=0, samples_planned=0,
                          decoded_frames=0, preroll_frames=0, evaluated_frames=0,
                          supporting_samples=0, conflicting_samples=0, percent=None)
        self.decoding = (0, 0)

    @property
    def elapsed(self):
        return round(time.monotonic()-self.started, 3)

    def emit(self, phase=None, **changes):
        self.state.update(changes)
        now = time.monotonic()
        if phase is None and now-self.last < .5:
            return
        self.last = now
        if phase is not None:
            self.state["phase"] = phase
        self.sink(dict(self.state, event="progress", elapsed_seconds=self.elapsed,
                       decoded_frames=self.state["decoded_frames"]+self.decoding[0],
                       preroll_frames=self.state["preroll_frames"]+self.decoding[1],
                       evaluated_frames=self.state["evaluated_frames"]))

    def decoded(self, decoded, preroll, _received):
        self.decoding = decoded, preroll
        self.emit()

    def completed(self, frames):
        self.decoding = (0, 0)
        self.emit("sample_ready", samples_completed=self.state["samples_completed"]+1,
                  decoded_frames=self.state["decoded_frames"]+frames.decoded,
                  preroll_frames=self.state["preroll_frames"]+frames.preroll,
                  evaluated_frames=self.state["evaluated_frames"]+len(frames.pts))


def windows(frame_count, count, manual):
    minimum = max(7, MIN_PHASE_PAIRS * max((*AUTO_PERIODS, sum(manual))) + 1)
    # Reserve room for two independent checks on short clips.
    first = min(max(count, minimum), max(1, frame_count // 3, frame_count - REQUIRED_CHECKS * minimum))
    yield 0, first
    remaining = frame_count - first
    length = min(max(CHECK_FRAMES, minimum), max(minimum, remaining // 4), remaining // REQUIRED_CHECKS)
    if length < 7:
        return
    slots = min(4, remaining // length)
    last = frame_count - length
    # Use two distant windows first, then the remaining windows if more evidence is needed.
    for slot in dict.fromkeys(((slots-1)//2, slots-1, *range(slots))):
        yield first + (last-first)*slot//(slots-1), length


def raster(pts, stream):
    rate = stream.raster_rate
    positions = np.asarray([round((stamp-stream.start)*rate) for stamp in pts], dtype=np.int64)
    tolerance = min(Fraction(1, 4)/rate, stream.time_base/2 + Fraction(1, 1000000))
    if (np.all(np.diff(positions) == 1)
            and all(abs(stamp-stream.start-int(n)/rate) <= tolerance for stamp, n in zip(pts, positions))):
        return positions
    return None


def sample_statistics(frames, stream, manual):
    if len(frames.pts) < 7:
        return dict(status="too_few_pairs")
    differences = luma_differences(frames.gray)
    motion = np.quantile(differences, .9)
    if motion < MIN_MOTION:
        return dict(status="insufficient_motion", luma_difference_p90=number(motion))
    positions = raster(frames.pts, stream)
    if positions is None:
        return dict(status="off_frame_grid", luma_difference_p90=number(motion))

    period_requested = sum(manual)
    offsets = tuple(accumulate(manual[:-1], initial=0))
    hints = []
    for period in sorted(set(AUTO_PERIODS) | ({period_requested} if manual else set())):
        patterns = ()
        if period == period_requested and len(offsets) > 1:
            patterns = {tuple(sorted((phase+offset) % period for offset in offsets)) for phase in range(period)}
        groups = phase_groups(differences, positions[1:], period)
        periodic, motifs = phase_hints(groups, autocorrelation(differences, period), patterns)
        hints.extend(periodic)
        hints.extend(motifs)
    hints.sort(key=lambda hint: (-hint["score"], hint["period"]))
    return dict(status="periodic_evidence" if hints else "no_periodic_evidence", hints=hints,
                first_native_frame=int(positions[0]), luma_difference_p90=number(motion))


class Sampler:
    def __init__(self, source, stream, progress, threads, width, count, hardware, share_process_group, manual):
        self.source, self.stream, self.progress = source, stream, progress
        self.threads, self.width, self.hardware = threads, width, hardware
        self.share_process_group, self.manual = share_process_group, manual
        self.samples = []
        self.pending = iter(windows(round(stream.duration*stream.raster_rate), count, manual))

    def take(self, role):
        window = next(self.pending, None)
        if window is None:
            return None
        index, count = window
        stream = self.stream

        def timestamp(index):
            return stream.start + round(index / stream.raster_rate / stream.time_base)*stream.time_base

        start = timestamp(index)
        number_in_report = len(self.samples) + 1
        self.progress.emit("decoding", samples_planned=number_in_report, sample=number_in_report,
                           sample_role=role, requested_start=str(start))
        # Timestamp bounds keep the windows disjoint even if a seek or duration estimate is imprecise.
        frames = decode(self.source, stream, start, count, self.width, self.threads,
                        self.progress.decoded, self.progress.emit, stop=timestamp(index+count),
                        hardware=self.hardware, share_process_group=self.share_process_group)
        self.progress.emit("evaluating_frames")
        sample = dict(sample=number_in_report, role=role, requested_start=str(start),
                      first_pts=str(frames.pts[0]) if frames.pts else None,
                      last_pts=str(frames.pts[-1]) if frames.pts else None,
                      evaluated_frames=len(frames.pts), decoded_frames=frames.decoded, preroll_frames=frames.preroll,
                      decode_seconds=round(frames.seconds, 3),
                      **sample_statistics(frames, stream, self.manual))
        self.samples.append(sample)
        self.progress.completed(frames)
        return sample


def hint_key(hint):
    phases = tuple(hint["phases"]) if "phases" in hint else (hint["phase"],)
    return hint["period"], phases


def matches_request(hint, manual):
    gaps = tuple(hint.get("gaps", (hint["period"],)))
    return len(gaps) == len(manual) and any(gaps == manual[i:]+manual[:i] for i in range(len(manual)))


def model(hint):
    period, phases = hint_key(hint)
    return dict(models=[dict(family="pattern" if len(phases) > 1 else "integer",
                             clock="pts_frame_grid", period=str(period), phase=str(phases[0]),
                             gaps=hint.get("gaps", []), rationale="relative_luma_phase_statistics")])


def verify_hint(candidate, sample):
    hints = sample.get("hints", ())
    matching = next((hint for hint in hints if hint_key(candidate) == hint_key(hint)), None)
    if matching is not None:
        return dict(sample=sample["sample"], status="supported", **matching)
    if hints:
        return dict(sample=sample["sample"], status="different_cadence", **hints[0])
    return dict(sample=sample["sample"], status=sample["status"])


def search(sampler, manual):
    progress = sampler.progress
    history, checks = [], []
    if manual:
        progress.emit("requested_hypothesis", hypothesis=dict(requested_gaps=list(manual)))
    while (sample := sampler.take("derive")) is not None:
        if sample["status"] == "off_frame_grid":
            return None, "off_frame_grid", history, None
        if sample.get("hints"):
            break
    if sample is None:
        return None, "no_supported_initial_hypothesis", history, None

    ranked = sample["hints"]
    if manual:
        requested = [hint for hint in ranked if matches_request(hint, manual)]
        if requested:
            ranked = requested + [hint for hint in ranked if hint not in requested]
        else:
            history.append(dict(hypothesis=dict(requested_gaps=list(manual)), fit=sample["sample"],
                                decision="all_requested_phases_contradicted", audit=[]))
    first_seconds = progress.elapsed
    for index, candidate in enumerate(ranked[:MAX_ATTEMPTS-len(history)]):
        hypothesis = model(candidate)
        progress.emit("hypothesis_formed" if index == 0 else "hypothesis_refined", hypothesis=hypothesis,
                      supporting_samples=0, conflicting_samples=0)
        audit, supported = [], 0
        attempt = dict(hypothesis=hypothesis, fit=sample["sample"], statistics=candidate, audit=audit)
        history.append(attempt)
        while True:
            if len(audit) == len(checks):
                independent = sampler.take("audit")
                if independent is None:
                    attempt["decision"] = "insufficient_audit_evidence"
                    break
                checks.append(independent)
            check = verify_hint(candidate, checks[len(audit)])
            audit.append(check)
            supported += check["status"] == "supported"
            conflict = check["status"] in ("different_cadence", "off_frame_grid")
            progress.emit("independent_audit", supporting_samples=supported, conflicting_samples=int(conflict))
            if conflict:
                attempt["decision"] = "contradicted_in_audit"
                break
            if supported >= REQUIRED_CHECKS and len(audit) == len(checks):
                attempt["decision"] = "supported_by_independent_samples"
                return hypothesis, attempt["decision"], history, first_seconds
    return None, history[-1]["decision"], history, first_seconds


def analyze(source, sink=lambda _: None, *, manual=(), threads=4, width=320, count=INITIAL_FRAMES,
            hardware=False, stream_index=None, share_process_group=False):
    progress = Progress(sink)
    progress.emit("probing_metadata")
    original = signature(source)
    stream = probe(source, progress.emit, stream_index, share_process_group=share_process_group)
    cadence, history, samples, first_seconds = None, [], [], None
    decision = "source_duration_unavailable"
    if stream.duration and stream.duration > 0:
        sampler = Sampler(source, stream, progress, threads, width, count, hardware, share_process_group, manual)
        cadence, decision, history, first_seconds = search(sampler, manual)
        samples = [{key: value for key, value in sample.items() if key != "hints"} for sample in sampler.samples]
    if signature(source) != original:
        raise MediaError("The source changed during diagnosis")
    original_rate = repeated = None
    if cadence:
        accepted = cadence["models"][0]
        repeated = Fraction(len(accepted["gaps"]) or 1, int(accepted["period"]))
        original_rate = stream.raster_rate*(1-repeated)
    totals = {key: progress.state[key] for key in ("decoded_frames", "evaluated_frames", "preroll_frames")}
    progress.emit("finished", decision=decision)
    return dict(format=FORMAT, version=2, decision=decision,
                stream=dict(index=stream.index, codec=stream.codec, width=stream.width, height=stream.height,
                            declared_rate=str(stream.declared_rate) if stream.declared_rate else None,
                            container_average_rate=str(stream.average_rate) if stream.average_rate else None,
                            native_time_base=str(stream.time_base), start_pts_seconds=str(stream.start),
                            duration_seconds=str(stream.duration) if stream.duration else None),
                requested_gaps=list(manual), cadence=cadence,
                estimated_original_rate=str(original_rate) if original_rate else None,
                estimated_repeated_fraction=str(repeated) if repeated else None,
                samples=samples, hypotheses=history,
                evidence_metric="relative luma phase statistics on independent samples",
                verification=dict(required=True, automatic=False,
                                  command="analyze_cadence.py analyze <source> --report <analysis.json>"),
                processing=dict(**totals, sample_count=len(samples), first_hypothesis_seconds=first_seconds,
                                total_seconds=progress.elapsed, analysis_width=width, decode_threads=threads,
                                decoding="cuda" if hardware else "cpu"))


def write_report(path, document):
    # Exclusive publication after the complete report has been written, even on interruption.
    with tempfile.NamedTemporaryFile(mode="w", encoding="utf-8", dir=path.parent) as staged:
        json.dump(document, staged, indent=2, ensure_ascii=False, allow_nan=False)
        staged.write("\n")
        staged.flush()
        os.link(staged.name, path)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    manual = parser.add_mutually_exclusive_group()
    manual.add_argument("--period", type=int, choices=range(2, 31), metavar="FRAMES")
    manual.add_argument("--gaps", metavar="FRAMES,FRAMES", help="Cyclic motif, for example 5,6")
    parser.add_argument("--report", type=Path, help="New JSON report file (default: stdout)")
    parser.add_argument("--threads", type=int, default=4, choices=range(1, 17), metavar="N")
    parser.add_argument("--width", type=int, choices=(240, 320, 480), default=320)
    args = parser.parse_args()

    def stop(*_):
        raise KeyboardInterrupt

    def events(event):
        print(json.dumps(event, ensure_ascii=False), file=sys.stderr, flush=True)

    signal.signal(signal.SIGTERM, stop)
    signal.signal(signal.SIGINT, stop)
    try:
        manual_gaps = tuple(map(int, args.gaps.split(","))) if args.gaps else (args.period,) if args.period else ()
        if args.gaps and not (2 <= len(manual_gaps) <= 4 and len(set(manual_gaps)) > 1
                              and all(2 <= n <= 30 for n in manual_gaps)):
            raise ValueError("Use a motif of two to four gaps in 2–30 frames with at least two distinct gaps")
        if not args.source.is_file():
            raise ValueError("Provide a regular local video file")
        if args.report:
            require_new([args.report])
        document = analyze(args.source.resolve(), events, manual=manual_gaps, threads=args.threads, width=args.width)
        if args.report:
            write_report(args.report, document)
        else:
            print(json.dumps(document, indent=2, ensure_ascii=False, allow_nan=False))
    except KeyboardInterrupt:
        events(dict(event="cancelled"))
        return 130
    except (OSError, ValueError, MediaError, subprocess.SubprocessError) as error:
        message = str(error) if isinstance(error, MediaError) else "Invalid input or an unavailable media tool"
        events(dict(event="error", message=message))
        return 2
    return 0


if __name__ == "__main__":
    sys.exit(main())
