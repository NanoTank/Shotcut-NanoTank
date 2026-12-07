# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Measure decoded frames and audio against analytic motion and direct renders."""
from bisect import bisect_left, bisect_right
from fractions import Fraction
import json
import math
from pathlib import Path
import re
import subprocess
import sys
import tempfile

import numpy as np

from media import FFMPEG, probe, require, run, video_info
from scene import CLOCK, COLORS, CUES, DURATION, HEIGHT, SCENE_LUMA, WIDTH, state

W, H = 480, 270
FRAME_BYTES = W * H * 3 // 2
CHROMA_X = (np.arange(W // 2) + .5) * WIDTH / (W // 2) - .5
CHROMA_Y = (np.arange(H // 2) + .5) * HEIGHT / (H // 2) - .5
CUE_SECONDS = [Fraction(t, CLOCK) for t in CUES]


def aggregate(values):
    if not values:
        return None
    return dict(mean=round(float(np.mean(values)), 5), p95=round(float(np.percentile(values, 95)), 5),
                max=round(float(max(values)), 5))


def landmarks(data):
    pixels = np.frombuffer(data, np.uint8)
    luma = pixels[:W*H].reshape(H, W)
    chroma = pixels[W*H:].reshape(2, H//2, W//2).astype(np.int16)
    u, v = chroma
    objects = {}
    for name, (_, expected_u, expected_v) in COLORS.items():
        distance = np.abs(u - expected_u) + np.abs(v - expected_v)
        weight = np.maximum(0, 46 - distance)
        total = int(weight.sum())
        if total > 200:
            x = float(weight.sum(axis=0) @ CHROMA_X / total)
            y = float(weight.sum(axis=1) @ CHROMA_Y / total)
            objects[name] = (x, y)
    flash = float(luma[12:27, 12:38].mean()) > 180
    level = float(luma[12:27, 438:466].mean())
    scene = min(range(len(SCENE_LUMA)), key=lambda i: abs(level - SCENE_LUMA[i]))
    return dict(objects=objects, flash=flash, scene=scene)


def select(indices, count):
    if len(indices) == count:
        return ""
    ranges = []
    first = last = indices[0]
    for index in indices[1:]:
        if index != last + 1:
            ranges.append((first, last))
            first = index
        last = index
    ranges.append((first, last))
    expr = "+".join(f"between(n\\,{a}\\,{b})" for a, b in ranges)
    return f"select={expr},"


def tracking(command, directory):
    observed = []
    with tempfile.TemporaryFile() as log, subprocess.Popen(
            command, cwd=directory, stdout=subprocess.PIPE, stderr=log) as decoder:
        while data := decoder.stdout.read(FRAME_BYTES):
            require(len(data) == FRAME_BYTES, "Truncated tracking frame")
            observed.append(landmarks(data))
        require(decoder.wait() == 0, "FFmpeg visual measurement failed")
    return observed


def raw_tracking_args(label):
    return ["-map", label, "-an", "-fps_mode", "passthrough", "-f", "rawvideo",
            "-c:v", "rawvideo", "-threads:v", "1", "pipe:1"]


def reference_features(reference, directory, count):
    command = [*FFMPEG, "-v", "error", "-threads:v", "4", "-i", str(reference),
               "-vf", f"format=yuv420p,scale={W}:{H}:flags=area", *raw_tracking_args("0:v:0")]
    observed = tracking(command, directory)
    require(len(observed) == count, "Reference tracker disagrees with ffprobe")
    return observed


def visual_features(source, reference, pts, ref_pts, directory):
    paired = sorted(set(pts) & set(ref_pts))
    if not paired:
        return reference_features(source, directory, len(pts)), dict(
            matched_frames=0, unmatched_candidate_frames=len(pts),
            unmatched_reference_frames=len(ref_pts), psnr_db=None, identical=None, rmse_8bit=None)
    primary = [bisect_left(pts, time) for time in paired]
    secondary = [bisect_left(ref_pts, time) for time in paired]
    # Compare only equal physical timestamps. Keep all frames on the geometry branch.
    compare_file = directory / "pixels.psnr"
    graph = directory / "measure.filter"
    graph.write_text(
        f"[0:v]format=yuv420p,split[tracking][test];[tracking]scale={W}:{H}:flags=area[thumb];"
        f"[test]{select(primary, len(pts))}settb=1/120,setpts=N[testgrid];"
        f"[1:v]{select(secondary, len(ref_pts))}settb=1/120,setpts=N[refgrid];"
        f"[testgrid][refgrid]psnr=stats_file={compare_file.name}:shortest=1:repeatlast=0[comparison]",
        encoding="ascii")
    cmd = [*FFMPEG, "-v", "error", "-threads:v", "4", "-i", str(source),
           "-threads:v", "4", "-i", str(reference), "-filter_complex_script", str(graph),
           *raw_tracking_args("[thumb]"), "-map", "[comparison]",
           "-an", "-fps_mode", "passthrough", "-f", "null", "-"]
    observed = tracking(cmd, directory)
    require(len(observed) == len(pts), "Tracking frame count disagrees with ffprobe")
    psnr = re.findall(r"psnr_avg:([\d.]+|inf)", compare_file.read_text())
    require(len(psnr) == len(paired), "PSNR count disagrees with common PTS")
    mse = [255**2 * 10**(-float(value)/10) for value in psnr]
    mean_mse = float(np.mean(mse))
    return observed, dict(matched_frames=len(mse), unmatched_candidate_frames=len(pts)-len(mse),
                          unmatched_reference_frames=len(ref_pts)-len(mse),
                          psnr_db=round(10 * math.log10(255**2 / mean_mse), 4) if mean_mse else None,
                          identical=not mean_mse, rmse_8bit=aggregate([math.sqrt(m) for m in mse]))


def changes(values):
    return [i for i in range(1, len(values)) if values[i] != values[i-1]]


def first_flashes(frames, pts):
    return [t for i, t in enumerate(pts) if frames[i]["flash"] and
            (i == 0 or not frames[i-1]["flash"])]


def geometry(observed, pts, reference):
    errors, deviations, jumps, missing = [], [], [], []
    mathematical_deviations = []
    calibrated = 0
    expected = [state(t * CLOCK) for t in pts]
    object_errors = {name: [] for name in COLORS}
    for i, (frame, ideal) in enumerate(zip(observed, expected, strict=True)):
        for name, target in ideal["objects"].items():
            actual = frame["objects"].get(name)
            if actual is None:
                missing.append([i, name])
                continue
            error = math.dist(actual, target)
            errors.append(error)
            object_errors[name].append(error)
            if i == 0 or ideal["scene"] != expected[i-1]["scene"]:
                continue
            last = observed[i-1]["objects"].get(name)
            previous = expected[i-1]["objects"][name]
            if last is None:
                continue
            residual = math.hypot((actual[0]-last[0]) - (target[0]-previous[0]),
                                  (actual[1]-last[1]) - (target[1]-previous[1]))
            mathematical_deviations.append(residual)
            ideal_frame = reference.get(pts[i], {})
            ideal_last = reference.get(pts[i-1], {})
            tracked_target, tracked_previous = ideal_frame.get(name), ideal_last.get(name)
            if tracked_target is not None and tracked_previous is not None:
                # The same detector applied to the direct render cancels
                # rasterization/visibility bias when a target is partly occluded.
                residual = math.hypot((actual[0]-last[0]) - (tracked_target[0]-tracked_previous[0]),
                                      (actual[1]-last[1]) - (tracked_target[1]-tracked_previous[1]))
                calibrated += 1
            deviations.append(residual)
            if residual > 3:
                jumps.append([i, name, round(residual, 3)])
    seen = [f["scene"] for f in observed]
    target = [f["scene"] for f in expected]
    return dict(position_error_px=aggregate(errors),
                position_error_by_object_px={name: aggregate(values)
                                             for name, values in object_errors.items()},
                displacement_residual_px=aggregate(deviations),
                mathematical_displacement_residual_px=aggregate(mathematical_deviations),
                reference_calibrated_samples=calibrated, displacement_samples=len(deviations),
                jump_threshold_px=3,
                jump_transitions=len({row[0] for row in jumps}), jumps=jumps, untracked=missing,
                observed_cuts=changes(seen), expected_cuts=changes(target),
                cut_or_scene_mismatch_frames=[i for i, (a, b) in enumerate(zip(seen, target)) if a != b])


def audio_features(work, source):
    info = probe(work, source, "a:0", "stream=time_base,sample_rate,channels,duration_ts:"
                 "frame=best_effort_timestamp,nb_samples")
    if not info.get("streams") or not info.get("frames"):
        return [], None, None, dict(samples=0, discontinuities=[], audio_first_pts=None,
                                    audio_end_pts=None)
    stream = info["streams"][0]
    sample_rate = int(stream["sample_rate"])
    channels = int(stream["channels"])
    base = Fraction(stream["time_base"])
    frames = info["frames"]
    pts = [int(f["best_effort_timestamp"]) * base for f in frames]
    sizes = [int(f["nb_samples"]) for f in frames]
    starts = np.cumsum([0, *sizes[:-1]]).tolist()
    samples = np.frombuffer(run(work, [*FFMPEG, "-v", "error", "-i", str(source),
                                       "-map", "0:a:0", "-vn", "-c:a", "pcm_s16le", "-f", "s16le", "-"]),
                            dtype="<i2").reshape(-1, channels)
    require(len(samples) == sum(sizes), "Audio decode count disagrees with ffprobe")
    loud = np.flatnonzero(np.max(np.abs(samples.astype(np.int32)), axis=1) > 6000)
    edges = [int(loud[i]) for i in range(len(loud))
             if i == 0 or int(loud[i] - loud[i-1]) > sample_rate // 5]
    events = []
    for edge in edges:
        packet = bisect_right(starts, edge) - 1
        events.append(pts[packet] + Fraction(edge - starts[packet], sample_rate))
    discontinuities = [str(b-a-Fraction(size, sample_rate))
                       for a, b, size in zip(pts, pts[1:], sizes)
                       if abs(b-a-Fraction(size, sample_rate)) > base]
    end = pts[-1] + Fraction(sizes[-1], sample_rate)
    declared = stream.get("duration_ts")
    return events, pts[0], end, dict(sample_rate=sample_rate, samples=len(samples), channels=channels,
                                    discontinuities=discontinuities, audio_first_pts=str(pts[0]),
                                    audio_end_pts=str(end),
                                    declared_duration_s=str(int(declared)*base) if declared is not None else None)


def pair_markers(events):
    by_cue = {}
    for event in events:
        index = min(range(len(CUE_SECONDS)), key=lambda i: abs(event-CUE_SECONDS[i]))
        cue = CUE_SECONDS[index]
        if abs(event-cue) < Fraction(3, 4):
            if index not in by_cue or abs(event-cue) < abs(by_cue[index]-cue):
                by_cue[index] = event
    return by_cue


def sync(audio, optical, ref_pts):
    sound, image = pair_markers(audio), pair_markers(optical)
    results, offsets, residuals, cue_times = [], [], [], []
    for i, cue in enumerate(CUE_SECONDS):
        v, a = image.get(i), sound.get(i)
        reference = ref_pts[bisect_left(ref_pts, cue)]
        actual = v-a if v is not None and a is not None else None
        grid_delta = reference-cue
        residual = actual-grid_delta if actual is not None else None
        if residual is not None:
            offsets.append(float(actual)*1000)
            residuals.append(float(residual)*1000)
            cue_times.append(float(cue))
        results.append(dict(cue_s=str(cue), audio_s=str(a) if a is not None else None,
                            visual_s=str(v) if v is not None else None,
                            expected_optical_s=str(reference), expected_grid_delta_ms=float(grid_delta)*1000,
                            av_offset_ms=float(actual)*1000 if actual is not None else None,
                            grid_adjusted_offset_ms=float(residual)*1000 if residual is not None else None))
    return dict(markers=results, missing_audio=len(CUES)-len(sound), missing_optical=len(CUES)-len(image),
                unmatched_audio=len(audio)-len(sound), unmatched_optical=len(optical)-len(image),
                global_raw_av_offset_ms=float(np.median(offsets)) if offsets else None,
                global_median_ms=float(np.median(residuals)) if residuals else None,
                local_abs_residual_ms=aggregate([abs(x) for x in residuals]),
                drift_ms_per_s=float(np.polyfit(cue_times, residuals, 1)[0]) if len(residuals)>1 else None,
                last_minus_first_ms=residuals[-1]-residuals[0] if len(residuals)>1 else None)


def timing(pts, tail, container, ref_pts, expected_end, audio_end, audio_start):
    intervals = [b-a for a, b in zip(pts, pts[1:])]
    interval_counts = {str(dt): intervals.count(dt) for dt in sorted(set(intervals))}
    video_end = pts[-1]+tail if tail else None
    duration = Fraction(DURATION, CLOCK)
    reference_set, candidate_set = set(ref_pts), set(pts)
    return dict(frames=len(pts), pts_s=[str(t) for t in pts], distinct_intervals_s=interval_counts,
                video_first_pts_s=str(pts[0]), video_end_s=str(video_end) if video_end is not None else None,
                video_duration_error_ms=float(video_end-pts[0]-expected_end)*1000
                if video_end is not None else None,
                container_duration_s=str(container), container_error_ms=float(container-duration)*1000,
                audio_duration_error_ms=float(audio_end-audio_start-duration)*1000 if audio_end is not None else None,
                end_av_delta_ms=float(video_end-audio_end)*1000
                if video_end is not None and audio_end is not None else None,
                expected_frames=len(ref_pts), missing_grid_pts_s=[str(t) for t in sorted(reference_set-candidate_set)],
                extra_grid_pts_s=[str(t) for t in sorted(candidate_set-reference_set)])


def measure(work, source, reference, directory, source_info=None, ref_info=None):
    info = source_info if source_info is not None else video_info(work, source)
    ref = ref_info if ref_info is not None else video_info(work, reference)
    fmt, pts, tail, container = info
    require((fmt["width"], fmt["height"]) == (WIDTH, HEIGHT),
            "Expected 1920 × 1080 benchmark media")
    feature_cache = work.path / f"{reference.stem}.tracking"
    if not feature_cache.exists():
        features = run(work, [sys.executable, "-B", str(Path(__file__)), "--reference",
                              str(reference), str(work.path), str(len(ref[1]))])
        feature_cache.write_bytes(features)
    feature_input = directory / "feature-pts.input"
    feature_input.write_text(json.dumps([[str(x) for x in pts], [str(x) for x in ref[1]]]))
    data = json.loads(run(work, [sys.executable, "-B", str(Path(__file__)), str(source),
                                 str(reference), str(directory), str(feature_input), str(feature_cache)]))
    sound, audio_start, audio_end, audio_stats = audio_features(work, source)
    return dict(timing=timing(pts, tail, container, ref[1], ref[1][-1]+ref[2], audio_end, audio_start),
                geometry=data["geometry"], pixel_error=data["pixels"],
                audio=audio_stats, sync=sync(sound, [Fraction(x) for x in data["optical"]], ref[1]))


if __name__ == "__main__":
    if sys.argv[1] == "--reference":
        reference, directory = map(Path, sys.argv[2:4])
        print(json.dumps(reference_features(reference, directory, int(sys.argv[4]))))
    else:
        source, reference, directory, stamp_file, cache = map(Path, sys.argv[1:])
        pts, ref_pts = ([Fraction(t) for t in track] for track in json.loads(stamp_file.read_text()))
        reference_objects = {t: frame["objects"] for t, frame in zip(
            ref_pts, json.loads(cache.read_text()), strict=True)}
        observed, pixels = visual_features(source, reference, pts, ref_pts, directory)
        print(json.dumps(dict(geometry=geometry(observed, pts, reference_objects), pixels=pixels,
                              optical=[str(t) for t in first_flashes(observed, pts)])))
