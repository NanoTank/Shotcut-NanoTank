# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Read-only, hypothesis-driven preliminary diagnosis from independent video samples."""
import argparse
from fractions import Fraction
import json
import os
from pathlib import Path
import signal
import subprocess
import sys
import tempfile
import time

import cv2 as cv

from artifacts import require_new
from quick_decode import MediaError, decode, probe, signature
from quick_evidence import observe
from quick_model import Forecast, assess, fit, manual_models, refine


FORMAT = "nanotank.cadence.quick-diagnosis"
BASE_SCREEN = (30, 60)
BASE_AUDIT = (20, 80)


class Progress:
    def __init__(self, sink):
        self.sink = sink
        self.started = time.monotonic()
        self.last = float("-inf")
        self.state = dict(hypothesis=None, samples_completed=0, samples_planned=0,
                          decoded_frames=0, preroll_frames=0, evaluated_frames=0,
                          confirmed=0, contradicted=0, missed=0, percent=None)
        self.decoding = (0, 0)
        self.evaluating = 0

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
                       evaluated_frames=self.state["evaluated_frames"]+self.evaluating))

    def decoded(self, decoded, preroll, _received):
        self.decoding = decoded, preroll
        self.emit()

    def evaluated(self, count):
        self.evaluating = count
        self.emit()

    def completed(self, sample):
        self.decoding = (0, 0)
        self.evaluating = 0
        self.emit("sample_ready", samples_completed=self.state["samples_completed"]+1,
                  decoded_frames=self.state["decoded_frames"]+sample.decoded,
                  preroll_frames=self.state["preroll_frames"]+sample.preroll,
                  evaluated_frames=self.state["evaluated_frames"]+len(sample.observations))


class Sampler:
    def __init__(self, source, stream, progress, threads, width, count, hardware, share_process_group):
        self.source, self.stream, self.progress = source, stream, progress
        self.threads, self.width, self.hardware = threads, width, hardware
        self.share_process_group = share_process_group
        self.count = min(count, max(8, int(stream.duration*stream.raster_rate*Fraction(9, 100))))
        self.samples = []
        self.requested = set()

    def take(self, offsets, role):
        offsets = tuple(p for p in offsets if p not in self.requested)
        if not offsets:
            return []
        self.progress.emit("sampling", samples_planned=self.progress.state["samples_planned"]+len(offsets))
        group = []
        for offset in offsets:
            self.requested.add(offset)
            start = self.stream.start + self.stream.duration*offset/100
            previous = [(old.pts[0], old.end) for old in self.samples if old.pts]
            if any(first <= start <= last for first, last in previous):
                self.progress.emit("overlapping_request_skipped", requested_start=str(start),
                                   samples_planned=self.progress.state["samples_planned"]-1)
                continue
            stop = min((first for first, _ in previous if first > start), default=None)
            self.progress.emit("decoding", sample=len(self.samples)+1, sample_role=role,
                               requested_start=str(start))
            frames = decode(self.source, self.stream, start, self.count, self.width, self.threads,
                            self.progress.decoded, self.progress.emit, stop=stop, hardware=self.hardware,
                            share_process_group=self.share_process_group)
            self.progress.emit("evaluating_frames")
            sample = observe(frames, len(self.samples)+1, role, start, self.progress.evaluated)
            self.samples.append(sample)
            self.progress.completed(sample)
            if sample.pts:
                group.append(sample)
        return group


def check(sampler, forecast, samples, role, results=None):
    progress = sampler.progress
    results = [] if results is None else results
    progress.emit(role, hypothesis=forecast.record(),
                  **{key: sum(r[key] for r in results) for key in ("confirmed", "contradicted", "missed")})
    for sample in samples:
        results.append(assess(forecast, sample, sampler.stream))
        progress.emit(None, **{key: sum(r[key] for r in results) for key in ("confirmed", "contradicted", "missed")})
    progress.emit(f"{role}_complete")
    return results


def passes(results, forecast, duration):
    supported = [result for result in results if result["supported"]]
    if len(supported) < 2 or contradicted(results):
        return False
    models = {tuple(result["model"][k] for k in ("family", "period", "phase", "clock")) for result in supported}
    starts = [Fraction(result["first_pts"]) for result in supported]
    return max(starts)-min(starts) >= duration/6 and len(models) >= (2 if forecast.second else 1)


def contradicted(results):
    return any(result["contradicts"] for result in results)


def extend_checks(sampler, forecast, offsets, results, role, phase):
    for offset in offsets:
        if passes(results, forecast, sampler.stream.duration) or contradicted(results):
            break
        extra = sampler.take((offset,), role)
        if extra:
            check(sampler, forecast, extra, phase, results)


def initial_forecast(sampler, manual, history):
    samples = []
    for offset in (0, 40, 90):
        samples += sampler.take((offset,), "derive")
        sampler.progress.emit("forming_hypothesis")
        ranked = fit(samples, sampler.stream, manual, tick=sampler.progress.emit)
        if ranked:
            return ranked[0], samples
        if manual and samples:
            requested = [Forecast(model) for model in manual_models(manual)]
            tests = [[assess(forecast, sample, sampler.stream) for sample in samples] for forecast in requested]
            if all(contradicted(per_phase) for per_phase in tests):
                history.append(dict(hypothesis=dict(requested_gaps=list(manual), phase="unknown"),
                                    decision="all_requested_phases_contradicted", phase_checks=tests))
                ranked = fit(samples, sampler.stream, tick=sampler.progress.emit)
                if ranked:
                    return ranked[0], samples
                # The requested family was contradicted; future derivation may consider alternatives.
                manual = ()
    return None, samples


def search(sampler, manual):
    history = []
    if manual:
        sampler.progress.emit("requested_hypothesis", hypothesis=dict(requested_gaps=list(manual), phase="unknown"))
    forecast, training = initial_forecast(sampler, manual, history)
    if forecast is None:
        return None, "no_supported_initial_hypothesis", history, None
    first_seconds = sampler.progress.elapsed
    sampler.progress.emit("hypothesis_formed", hypothesis=forecast.record())
    # The audit positions stay unobserved until a candidate survives screening.
    screened = sampler.take(BASE_SCREEN, "screen")
    results = check(sampler, forecast, screened, "screening")
    attempt = dict(hypothesis=forecast.record(), screen=results)
    history.append(attempt)
    if contradicted(results):
        attempt["decision"] = "contradicted_in_screen"
        sampler.progress.emit("refining_from_contradictions")
        alternative = refine(training+screened, sampler.stream, forecast, tick=sampler.progress.emit)
        if alternative is None:
            # An additional window can distinguish a local change from a broadly wrong model.
            screened += sampler.take((50,), "refine")
            alternative = refine(training+screened, sampler.stream, forecast, tick=sampler.progress.emit)
        if alternative is None:
            return None, "no_supported_alternative", history, first_seconds
        forecast = alternative
        sampler.progress.emit("hypothesis_refined", hypothesis=forecast.record())
        screened = sampler.take((10, 70), "rescreen")
        results = check(sampler, forecast, screened, "screening")
        attempt = dict(hypothesis=forecast.record(), screen=results)
        history.append(attempt)
    extend_checks(sampler, forecast, (50, 90, 10, 70), results, "screen_extension", "screening")
    if not passes(results, forecast, sampler.stream.duration):
        attempt["decision"] = "contradicted_in_screen" if contradicted(results) else "insufficient_screen_evidence"
        return None, attempt["decision"], history, first_seconds

    audit_samples = sampler.take(BASE_AUDIT, "audit")
    audit = check(sampler, forecast, audit_samples, "independent_audit")
    # Never use audit evidence to change a hypothesis or its parameters.
    extend_checks(sampler, forecast, (50, 90), audit, "audit_extension", "independent_audit")
    attempt["audit"] = audit
    if not passes(audit, forecast, sampler.stream.duration):
        attempt["decision"] = "contradicted_in_audit" if contradicted(audit) else "insufficient_audit_evidence"
        return None, attempt["decision"], history, first_seconds
    attempt["decision"] = "supported_by_independent_samples"
    return forecast, attempt["decision"], history, first_seconds


def rates(model, stream):
    if model.family == "time":
        rate = stream.average_rate
        repeat_share = 1/(model.period*rate) if rate else None
    else:
        rate = stream.raster_rate
        repeat_share = max(1, len(model.motif))/model.period
    if rate and repeat_share is not None and 0 < repeat_share < 1:
        return dict(estimated_original_rate=str((rate*(1-repeat_share)).limit_denominator(10000)),
                    estimated_repeated_fraction=str(repeat_share.limit_denominator(10000)))
    return dict(estimated_original_rate=None, estimated_repeated_fraction=None)


def analyze(source, sink=lambda _: None, *, manual=(), threads=4, width=320, count=48, hardware=False,
            stream_index=None, share_process_group=False):
    progress = Progress(sink)
    progress.emit("probing_metadata")
    original = signature(source)
    cv.setNumThreads(1)
    cv.ocl.setUseOpenCL(False)
    stream = probe(source, progress.emit, stream_index, share_process_group=share_process_group)
    searched = None
    history, samples, first_seconds = [], [], None
    decision = "source_duration_unavailable"
    if stream.duration and stream.duration > 0:
        count = max(count, 4*max(manual)+4) if manual else count
        sampler = Sampler(source, stream, progress, threads, width, count, hardware, share_process_group)
        searched, decision, history, first_seconds = search(sampler, manual)
        samples = [sample.record() for sample in sampler.samples]
    if signature(source) != original:
        raise MediaError("The source changed during diagnosis")
    estimates = dict(estimated_original_rate=None, estimated_repeated_fraction=None)
    local = []
    if searched and searched.second:
        local = [dict(model=m, **rates(model, stream))
                 for m, model in zip(searched.record()["models"], (searched.first, searched.second))]
    elif searched:
        estimates = rates(searched.first, stream)
    totals = {key: progress.state[key] for key in ("decoded_frames", "evaluated_frames", "preroll_frames")}
    progress.emit("finished", decision=decision)
    return dict(format=FORMAT, version=1, decision=decision,
                stream=dict(index=stream.index, codec=stream.codec, width=stream.width, height=stream.height,
                            declared_rate=str(stream.declared_rate) if stream.declared_rate else None,
                            container_average_rate=str(stream.average_rate) if stream.average_rate else None,
                            native_time_base=str(stream.time_base), start_pts_seconds=str(stream.start),
                            duration_seconds=str(stream.duration) if stream.duration else None),
                requested_gaps=list(manual), cadence=searched.record() if searched else None,
                **estimates, local_estimates=local, samples=samples, hypotheses=history,
                evidence_metric="confirmation and coverage describe sampled observations, not probabilities",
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
