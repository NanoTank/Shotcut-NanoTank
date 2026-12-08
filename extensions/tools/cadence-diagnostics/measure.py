# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Read one user-selected file descriptor and emit path-free scalar measurements."""
from fractions import Fraction
import json
from math import ceil
import os
from pathlib import Path
import re
import stat
import subprocess
import sys

BASE = Path(__file__).resolve().parent
sys.path.insert(0, str(BASE))

from local_only import restrict_sockets


FORMATS = "mov,matroska,avi,mpegts,mpeg,flv,asf,ogg,mxf,nut,ivf"
FRAME = re.compile(rb"\bn:\s*(\d+)\s+pts:\s*(-?\d+)\b")
PLANES = re.compile(rb"\bplane_checksum:\[([^\]]+)\]")
TIME_BASE = re.compile(rb"\bconfig in time_base:\s*(\d+/\d+)")
# Decision constants in the bundled 8d51bd0c quick_evidence, evidence and observe.
LEGACY_THRESHOLDS = {
    "sample": {
        "quiet_tile_energy_below": .24, "cut_luma_above": 20, "cut_histogram_distance_above": .27,
        "cut_margin_frames": 2, "motion_context_radius_frames": 5,
        "relative_energy_denominator_floor": .05, "low_cost_motion_at_least": 2,
        "low_cost_tile_energy_at_most": .85, "low_cost_relative_energy_at_most": .055,
        "structural_motion_above": .42, "structural_candidate_relative_energy_below": .37,
        "structural_tile_energy_at_most": 1.8, "structural_relative_energy_at_most": .09,
        "structural_similarity_residual_ratio_at_most": .08, "structural_flow_ratio_at_most": .25,
        "flow_reference_above": .4, "moving_original_relative_energy_above": .68,
    },
    "classify": {
        "exact_match_motion_above": .24, "distinct_relative_energy_above": .68,
        "distinct_motion_context_above": .38, "distinct_tile_energy_above": .45,
        "similar_flank_motion_above": .20, "similar_context_motion_above": .42,
        "similar_relative_energy_below": .27, "similar_ssim_residual_ratio_below": .32,
        "stable_flow_ratio_below": .30, "similar_tile_energy_below": .28,
        "adaptive_confidence_at_least": .92, "similar_flow_ratio_at_most": .52,
    },
    "structural_comparison": {
        "neighbor_energy_quantile": .70, "coarse_motion_at_least": .40,
        "coarse_relative_energy_at_most": .78, "ssim_reference_floor": .0003,
        "flow_relative_energy_above": .1, "flow_ssim_ratio_above": .12,
        "flow_coarse_energy_above": .35, "minimum_verified_tracks": 6,
        "maximum_round_trip_track_error": .85,
    },
}


class DiagnosticError(Exception):
    pass


def emit(event, **fields):
    print(json.dumps(dict(event=event, **fields), allow_nan=False, separators=(",", ":")), flush=True)


def rational(value):
    try:
        return Fraction(value)
    except (ValueError, TypeError, ZeroDivisionError):
        return None


def identifier(value):
    return value if isinstance(value, str) and re.fullmatch(r"[a-z0-9_]{1,40}", value) else None


class Media:
    def __init__(self, fd, bundle):
        self.fd = fd
        self.bundle = bundle
        self.input_options = ["-protocol_whitelist", "fd", "-format_whitelist", FORMATS, "-fd", str(fd)]

    def run(self, tool, args, timeout):
        os.lseek(self.fd, 0, os.SEEK_SET)
        # Keep the application and decoder environments independent.
        env = dict(PATH="/usr/bin:/bin", LC_ALL="C", LD_LIBRARY_PATH=str(self.bundle/"lib"))
        try:
            result = subprocess.run([self.bundle/"bin"/tool, *args], env=env, pass_fds=(self.fd,),
                                    stdin=subprocess.DEVNULL, capture_output=True, timeout=timeout)
        except subprocess.TimeoutExpired as error:
            raise DiagnosticError("timeout") from error
        if result.returncode:
            raise DiagnosticError("unreadable_video")
        return result

    def probe(self):
        fields = ("index,codec_name,pix_fmt,width,height,r_frame_rate,avg_frame_rate,"
                  "time_base,start_pts,start_time,duration_ts,duration")
        result = self.run("ffprobe", ["-v", "error", *self.input_options, "-select_streams", "V:0",
                          "-show_entries", f"stream={fields}:format=start_time,duration",
                          "-of", "json", "fd:"], 20)
        payload = json.loads(result.stdout)
        if not payload.get("streams"):
            raise DiagnosticError("unreadable_video")
        stream, container = payload["streams"][0], payload["format"]
        tick = rational(stream.get("time_base"))
        if not tick or tick <= 0 or min(stream["width"], stream["height"]) <= 0:
            raise DiagnosticError("unreadable_video")
        start_pts = rational(stream.get("start_pts"))
        duration_ticks = rational(stream.get("duration_ts"))
        start = start_pts * tick if start_pts is not None else next(
            (v for v in (rational(stream.get("start_time")), rational(container.get("start_time")))
             if v is not None), Fraction())
        duration = next((v for v in (duration_ticks * tick if duration_ticks is not None else None,
                        rational(stream.get("duration")), rational(container.get("duration")))
                        if v is not None and v > 0), None)
        return stream, tick, start, duration

    def decode(self, stream, tick, stream_start, start, frame_count):
        width = 320
        height = max(16, min(2 * width, 2 * round(width * stream["height"] / stream["width"] / 2)))
        seek = []
        if start > stream_start:
            timestamp_us = start * 1000000
            seek = ["-seek_timestamp", "1", "-ss", f"{timestamp_us.numerator // timestamp_us.denominator}us",
                    "-noaccurate_seek"]
        filter_graph = (f"trim=start_pts={ceil(start / tick)},trim=end_frame={frame_count},"
                        f"showinfo,scale={width}:{height}:flags=area,format=gray")
        args = ["-hide_banner", "-nostdin", "-nostats", "-loglevel", "info", "-copyts", "-noautorotate",
                "-threads", "4", "-filter_threads", "1", *self.input_options, *seek, "-i", "fd:",
                "-map", f"0:{stream['index']}", "-an", "-sn", "-dn", "-map_metadata", "-1",
                "-vf", filter_graph, "-fps_mode", "passthrough", "-frames:v", str(frame_count),
                "-c:v", "rawvideo", "-threads:v", "1", "-f", "rawvideo", "pipe:1"]
        result = self.run("ffmpeg", args, 180)
        pts, checksums = [], []
        input_clock = None
        for line in result.stderr.splitlines():
            if not line.startswith(b"[Parsed_showinfo_"):
                continue
            if match := TIME_BASE.search(line):
                input_clock = Fraction(match[1].decode())
            if match := FRAME.search(line):
                checksum = PLANES.search(line)
                if int(match[1]) != len(pts) or not checksum or int(match[2]) == -(2**63):
                    raise DiagnosticError("native_timing")
                pts.append(int(match[2]) * tick)
                checksums.append(checksum[1])
        if not pts and not result.stdout:
            return Frames((), (), np.empty((0, height, width), dtype=np.uint8), 0, 0, 0)
        if (input_clock != tick or len(result.stdout) != len(pts) * width * height
                or len(pts) > frame_count or pts[0] < start or any(b <= a for a, b in zip(pts, pts[1:]))):
            raise DiagnosticError("native_timing")
        gray = np.frombuffer(result.stdout, dtype=np.uint8).reshape((len(pts), height, width))
        return Frames(tuple(pts), tuple(checksums), gray, len(pts), 0, 0)


def structural_similarity(a, b):
    a, b = a.astype(np.float32), b.astype(np.float32)

    def smooth(field):
        return cv.GaussianBlur(field, (11, 11), 1.5)

    ma, mb = smooth(a), smooth(b)
    aa, bb, ab = ma * ma, mb * mb, ma * mb
    va, vb, cov = smooth(a * a) - aa, smooth(b * b) - bb, smooth(a * b) - ab
    score = ((2 * ab + 6.5025) * (2 * cov + 58.5225)) / ((aa + bb + 6.5025) * (va + vb + 58.5225))
    return number(np.clip(np.mean(score), -1, 1))


def pair_measurements(sample, number_in_report):
    # The original classifier receives the same analysis raster as the packaged quick diagnosis.
    legacy = observe(sample, number_in_report, "diagnostic", sample.pts[0], lambda _: None)
    gray = sample.gray
    size = (160, max(8, gray.shape[1] // 2))
    reduced = [cv.resize(frame, size, interpolation=cv.INTER_AREA) for frame in gray]
    absolute = np.asarray([cv.absdiff(a, b).mean() for a, b in zip(gray, gray[1:])])
    rows = []
    for i, observation in enumerate(legacy.observations[1:], 1):
        a, b = reduced[i - 1], reduced[i]
        mean_motion = maximum_motion = 0.0
        if not np.array_equal(a, b):
            flow = cv.calcOpticalFlowFarneback(a, b, None, .5, 3, 15, 3, 5, 1.2, 0)
            amplitude = cv.magnitude(flow[:, :, 0], flow[:, :, 1])
            mean_motion, maximum_motion = number(amplitude.mean()), number(amplitude.max())
        neighbors = np.concatenate((absolute[max(0, i - 6):i - 1], absolute[i:i + 5]))
        relative = ratio(absolute[i - 1], np.median(neighbors)) if len(neighbors) else None
        decision, reason = observation.verdict()
        rows.append(dict(
            frame=i, pts_seconds=number(sample.pts[i] - sample.pts[0]),
            luma_difference=number(absolute[i - 1]),
            luma_difference_normalized=number(absolute[i - 1] / 255),
            motion_mean=mean_motion, motion_max=maximum_motion,
            ssim=1.0 if absolute[i - 1] == 0 else structural_similarity(gray[i - 1], gray[i]),
            neighbor_difference_ratio=relative,
            legacy_label=observation.phase2_label, legacy_verdict=decision, legacy_reason=reason,
            legacy_exact_match=observation.native_match, legacy_hold=observation.hold,
            legacy_cut=observation.cut, legacy_cut_nearby=observation.cut_nearby,
            legacy_compression_residual=observation.compression_residual,
            legacy_luma_difference=number(observation.luma_difference),
            legacy_tile_energy=number(observation.coarse_energy), legacy_local_ratio=number(observation.local_ratio),
            legacy_ssim_residual_ratio=(number(observation.ssim_residual_ratio)
                                        if observation.ssim_residual_ratio is not None else None),
            legacy_flow_px=number(observation.flow_px) if observation.flow_px is not None else None,
            legacy_flow_ratio=number(observation.flow_ratio) if observation.flow_ratio is not None else None,
            legacy_motion_before=number(observation.motion_before),
            legacy_motion_after=number(observation.motion_after),
            legacy_motion_context=number(observation.motion_context),
        ))
    return rows, size


def timing(samples, tick):
    intervals = [b - a for stamps in samples for a, b in zip(stamps, stamps[1:])]
    if len(intervals) < 3:
        return "undetermined"
    if max(intervals) - min(intervals) > tick:
        return "vfr_indicated"
    return "cfr_compatible_in_samples"


def analyze(fd, bundle, options):
    count, samples = options["frames"], options["samples"]
    manual = options["period"]
    offset = rational(options["start"])
    if (type(count) is not int or not 2 <= count <= 1200 or type(samples) is not int or not 1 <= samples <= 5
            or (manual is not None and (type(manual) is not int or not 2 <= manual <= 30))
            or offset is None or offset < 0):
        raise DiagnosticError("invalid_options")
    media = Media(fd, bundle)
    stream, tick, stream_start, duration = media.probe()
    if duration is not None and offset >= duration:
        raise DiagnosticError("start_after_end")
    if duration is None and samples > 1:
        raise DiagnosticError("duration_unknown")
    first = stream_start + offset
    # Reserve the last slice for the final requested window.
    rate = rational(stream.get("avg_frame_rate")) or rational(stream.get("r_frame_rate")) or Fraction(30)
    last = max(first, stream_start + duration - (count + 1) / rate) if samples > 1 else first
    starts = [first] if samples == 1 else [first + (last - first) * i / (samples - 1) for i in range(samples)]
    report_samples, timestamps = [], []
    for i, requested in enumerate(starts, 1):
        # Windows are independent. If the remaining segment is short, use each frame only once.
        begin = max(requested, timestamps[-1][-1] + tick) if timestamps else requested
        if duration is not None and begin >= stream_start + duration:
            break
        emit("progress", sample=i, requested_samples=samples, stage="decode")
        frames = media.decode(stream, tick, stream_start, begin, count)
        if not frames.pts:
            break
        timestamps.append(frames.pts)
        if len(frames.pts) < 2:
            continue
        emit("progress", sample=i, requested_samples=samples, stage="measure")
        rows, motion_size = pair_measurements(frames, i)
        report_samples.append(dict(sample=len(report_samples) + 1, frames=len(frames.pts),
                                   luma_raster=[frames.gray.shape[2], frames.gray.shape[1]],
                                   motion_raster=list(motion_size), pairs=rows,
                                   statistics=statistics(rows, manual)))
    if not report_samples:
        raise DiagnosticError("too_few_frames")

    def rate_record(key):
        value = rational(stream.get(key))
        return [value.numerator, value.denominator] if value and value > 0 else None

    return dict(
        format="nanotank.cadence.diagnostics", version=1,
        stream=dict(width=stream["width"], height=stream["height"],
                    declared_frame_rate=rate_record("r_frame_rate"), average_frame_rate=rate_record("avg_frame_rate"),
                    codec=identifier(stream.get("codec_name")), pixel_format=identifier(stream.get("pix_fmt")),
                    timing=timing(timestamps, tick)),
        settings=dict(requested_frames_per_sample=count, requested_samples=samples, manual_period=manual),
        definitions=dict(
            frame="Index of second frame in each pair, relative to the first frame of the sample (index 0)",
            pts_seconds="Native presentation time in seconds relative to the first frame of the sample",
            luma_difference="Mean absolute difference at the luma raster, in 8-bit levels",
            luma_difference_normalized="Mean absolute luma difference divided by 255",
            motion="Optical flow magnitude in pixels per adjacent pair at the motion raster",
            ssim="Mean local structural similarity at the luma raster",
            neighbor_difference_ratio="Luma difference divided by median of up to five other pairs on each side",
            phase="Frame index modulo period, calculated independently for each sample",
            autocorrelation="Pearson correlation of the overlapping normalized luma series at each lag",
            timing="Timing indication from sampled native timestamps only",
        ),
        classifier=dict(version="8d51bd0c", mode="quick_pair_evidence", thresholds=LEGACY_THRESHOLDS),
        statistics_thresholds=dict(minimum_frames_per_phase=3, minimum_autocorrelation=.25, minimum_contrast=.20),
        shared_hints=shared_hints(report_samples), samples=report_samples,
    )


def main():
    global cv, np, Frames, observe, statistics, number, ratio, shared_hints
    try:
        restrict_sockets(allow_local=False)
    except OSError:
        emit("error", code="offline_isolation")
        return 2
    try:
        import cv2 as cv
        import numpy as np
        from phase_statistics import analyze as statistics, number, ratio, shared_hints

        sys.path.insert(0, str(BASE/"modules/adaptive-cadence-phase3"))
        from quick_decode import Frames
        from quick_evidence import observe

        cv.setNumThreads(1)
        cv.ocl.setUseOpenCL(False)
        options = json.load(sys.stdin)
        with os.fdopen(os.open(options.pop("source"), os.O_RDONLY | os.O_NONBLOCK), "rb") as source:
            before = os.fstat(source.fileno())
            if not stat.S_ISREG(before.st_mode):
                raise DiagnosticError("unreadable_video")
            report = analyze(source.fileno(), Path(sys.argv[1]), options)
            after = os.fstat(source.fileno())
            if (before.st_size, before.st_mtime_ns, before.st_ctime_ns) != (
                    after.st_size, after.st_mtime_ns, after.st_ctime_ns):
                raise DiagnosticError("source_changed")
        emit("result", report=report)
    except DiagnosticError as error:
        emit("error", code=str(error))
        return 2
    except Exception:
        emit("error", code="analysis_failed")
        return 2
    return 0


if __name__ == "__main__":
    sys.exit(main())
