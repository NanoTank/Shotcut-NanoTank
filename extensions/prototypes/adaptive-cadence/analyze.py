#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank.
# SPDX-License-Identifier: GPL-3.0-or-later
"""Analyze native decoded video frames and write a review bundle."""
import argparse
from contextlib import nullcontext
import csv
from fractions import Fraction
import json
from pathlib import Path
import re
import resource
import subprocess
import tempfile
import time

import cv2 as cv
import numpy as np

from cadence import fit, score
from review import render

SCHEMA = 3


def command_json(args):
    return json.loads(subprocess.check_output(args))


def image_metrics(previous, current, third):
    delta = cv.absdiff(previous, current)
    height, width = delta.shape
    tiles = cv.resize(delta.astype(np.float32), (max(1, width // 20),
                      max(1, height // 20)), interpolation=cv.INTER_AREA)
    histograms = [cv.calcHist([im], [0], None, [32], [0, 256]) / im.size
                  for im in (previous, current)]
    histogram = cv.compareHist(*histograms, cv.HISTCMP_BHATTACHARYYA)
    blending = None
    if third is not None:
        average = cv.addWeighted(third, .5, current, .5, 0)
        baseline = float(cv.absdiff(third, current).mean())
        if baseline > 4:
            blending = round(float(cv.absdiff(average, previous).mean()) / baseline, 4)
    y, x = np.unravel_index(tiles.argmax(), tiles.shape)
    center = (round((x + .5) * width / tiles.shape[1]),
              round((y + .5) * height / tiles.shape[0]))
    return float(delta.mean()), float(tiles[y, x]), histogram, blending, center


class Motion:
    def __init__(self, method):
        self.method = method
        self.dis = cv.DISOpticalFlow_create(cv.DISOPTICAL_FLOW_PRESET_ULTRAFAST) if method == "dis" else None

    def measure(self, before, after, mask=None):
        if self.method == "lk":
            points = cv.goodFeaturesToTrack(before, 240 if mask is None else 24, .003, 7, mask=mask)
            if points is None:
                return np.empty((0, 2))
            moved, forward, _ = cv.calcOpticalFlowPyrLK(before, after, points, None)
            returned, backward, _ = cv.calcOpticalFlowPyrLK(after, before, moved, None)
            valid = (forward.ravel() & backward.ravel()).astype(bool)
            valid &= np.linalg.norm(returned - points, axis=2).ravel() < 1.1
            return (moved - points).reshape(-1, 2)[valid]
        if self.method == "dis":
            dense = self.dis.calc(before, after, None)
        else:
            dense = cv.calcOpticalFlowFarneback(before, after, None, .5, 3, 15, 3, 5, 1.2, 0)
        return dense[::5, ::5].reshape(-1, 2)


def decode(source, stream, width, flow, directory=None, *,
           ffmpeg="ffmpeg", env=None, on_frame=None):
    width = min(stream["width"], width)
    height = max(1, round(stream["height"] * width / stream["width"]))
    motion = Motion(flow)
    rows, thumbs = [], []
    previous = third = None
    # showinfo runs before scaling and preserves decoded PTS and native planes.
    vf = f"showinfo,scale={width}:{height}:flags=area,format=gray"
    command = [str(ffmpeg), "-hide_banner", "-nostdin", "-loglevel", "info",
               "-copyts", "-noautorotate", "-filter_threads", "1", "-threads", "4", "-protocol_whitelist", "file,pipe", "-i", str(source),
               "-map", f"0:{stream['index']}", "-vf", vf, "-an", "-sn", "-dn",
               "-fps_mode", "passthrough", "-c:v", "rawvideo", "-threads", "1",
               "-f", "rawvideo", "pipe:1"]
    preview_file = (directory / "previews.pack").open("wb") if directory else nullcontext()
    with tempfile.TemporaryFile() as log, preview_file as pack:
        process = subprocess.Popen(command, stdout=subprocess.PIPE, stderr=log, env=env)
        try:
            while data := process.stdout.read(width * height):
                if len(data) != width * height:
                    raise ValueError("Truncated analysis frame")
                current = np.frombuffer(data, np.uint8).reshape(height, width)
                mad = local = histogram = speed = direction = coherence = 0.
                samples = 0
                blend = center = None
                if previous is not None:
                    mad, local, histogram, blend, center = image_metrics(previous, current, third)
                    if blend is not None:
                        rows[-1]["blend_residual"] = blend
                    if local > .20:
                        vectors = motion.measure(previous, current)
                        if flow == "lk" and local > 4 and len(vectors) >= 100:
                            # Numerous static features can win the corner budget
                            # and obscure a tiny object. Retry on its strongest tile.
                            magnitudes = np.linalg.norm(vectors, axis=1)
                            if np.quantile(magnitudes, .97) < .65:
                                x, y = center
                                mask = np.zeros_like(previous)
                                mask[max(0, y-24):y+25, max(0, x-24):x+25] = 255
                                local_vectors = motion.measure(previous, current, mask)
                                if len(local_vectors) >= 4:
                                    vectors = local_vectors
                        samples = len(vectors)
                        if samples:
                            lengths = np.linalg.norm(vectors, axis=1)
                            cutoff = max(.15, float(np.quantile(lengths, .93)))
                            active = vectors[lengths >= cutoff]
                            speed = float(np.quantile(lengths, .97))
                            if len(active):
                                average = active.mean(axis=0)
                                direction = float(np.degrees(np.arctan2(*average[::-1])))
                                coherence = float(np.linalg.norm(average) /
                                                  np.linalg.norm(active, axis=1).mean())
                rows.append(dict(frame=len(rows), difference=round(mad, 4),
                                 local_difference=round(local, 4), motion=round(speed, 4),
                                 direction=round(direction, 2), coherence=round(coherence, 3),
                                 samples=samples, blend_residual=None,
                                 change_x=center[0] if center else None,
                                 change_y=center[1] if center else None,
                                 cut=mad > 24 and histogram > .22, section=None, freeze=0))
                if pack:
                    small = cv.resize(current, (min(160, width), max(1, round(height * min(160, width) / width))),
                                      interpolation=cv.INTER_AREA)
                    ok, jpeg = cv.imencode(".jpg", small, [cv.IMWRITE_JPEG_QUALITY, 60])
                    if not ok:
                        raise RuntimeError("Preview encoding failed")
                    thumbs.append([pack.tell(), jpeg.size])
                    pack.write(jpeg.tobytes())
                if on_frame and len(rows) % 24 == 0:
                    on_frame(len(rows))
                third, previous = previous, current
            if process.wait():
                log.seek(max(0, log.seek(0, 2) - 5000))
                raise RuntimeError(log.read().decode(errors="replace"))
            log.seek(0)
            time_base = Fraction(stream["time_base"])
            times = []
            for line in log:
                match = re.search(rb"config in time_base: (\d+/\d+)", line)
                if match:
                    time_base = Fraction(match[1].decode())
                match = re.search(rb"\bn:\s*(\d+)\s+pts:\s*(\S+).*?plane_checksum:\[([^\]]+)\]", line)
                if match:
                    times.append((int(match[2]) if match[2] != b"NOPTS" else None,
                                  match[3], time_base))
            if len(times) != len(rows) or not rows:
                raise ValueError(f"Decoded frames and source timestamps disagree ({len(rows)}, {len(times)})")
            for i, (pts, checksum, base) in enumerate(times):
                rows[i].update(pts=pts, timestamp=float(pts * base) if pts is not None else None,
                               checksum_repeat=i > 0 and checksum == times[i-1][1])
        finally:
            process.stdout.close()
            if process.poll() is None:
                process.kill()
                process.wait()
    for i, row in enumerate(rows):
        near = [r["local_difference"] for r in rows[max(0, i-5):i] + rows[i+1:i+6] if not r["cut"]]
        row["neighbor_difference"] = float(np.quantile(near, .75)) if near else 0.
    return rows, thumbs


def classify_timing(rows):
    intervals = np.array([b["timestamp"] - a["timestamp"]
                          if a["timestamp"] is not None and b["timestamp"] is not None
                          else np.nan for a, b in zip(rows, rows[1:])])
    positive = intervals[np.isfinite(intervals) & (intervals > 0)]
    nominal = float(np.median(positive)) if len(positive) else None
    for i, row in enumerate(rows):
        dt = float(intervals[i-1]) if i and np.isfinite(intervals[i-1]) else None
        row["interval"] = dt
        row["timing"] = ("unknown" if dt is None else "non_monotonic" if dt <= 0 else
                         "gap_possible_missing_frame" if nominal and dt > 1.65 * nominal else
                         "irregular" if nominal and abs(dt - nominal) > .16 * nominal else "nominal")
        row["speed_pixels_per_second"] = round(row["motion"] / dt, 2) if dt and dt > 0 else None
        row["possible_blend"] = row["blend_residual"] is not None and row["blend_residual"] < .14 and not row["cut"]
    return nominal


def evaluate(rows, max_period, source_rate):
    score(rows)
    for row in rows:
        row["expected_duplicate"] = False
    sections = fit(rows, max_period)
    nominal = classify_timing(rows)
    varied = sum(r["interval"] is not None and r["timing"] != "nominal" for r in rows)
    if source_rate != "0/0" and varied <= 1:
        for section in sections:
            section["estimated_original_fps"] = str(Fraction(source_rate) * Fraction(
                section["period"] - section["duplicates_per_period"], section["period"]))
    visual = sum(r["classification"] == "visual" for r in rows)
    predicted = sum(r["classification"] == "predicted" for r in rows)
    return sections, nominal, varied, visual, predicted


def write_json(path, obj):
    path.write_text(json.dumps(obj, indent=2, allow_nan=False) + "\n", encoding="utf-8")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("output", type=Path, help="New directory for analysis and previews")
    parser.add_argument("--width", type=int, default=320)
    parser.add_argument("--flow", choices=["lk", "dis", "farneback"], default="lk")
    parser.add_argument("--max-period", type=int, default=150)
    parser.add_argument("--stream", type=int, help="Absolute FFmpeg video stream index")
    parser.add_argument("--reuse", type=Path, help="Reuse compatible measured metrics from an earlier report")
    args = parser.parse_args()
    if args.width < 64 or args.max_period < 2:
        parser.error("Width must be at least 64 and maximum period at least 2")
    cv.setNumThreads(1)
    timer = time.monotonic()
    source = args.source.resolve(strict=True)
    if not source.is_file():
        parser.error("Source must be a regular file")
    info = command_json(["ffprobe", "-v", "error", "-protocol_whitelist", "file,pipe", "-show_streams", "-of", "json", str(source)])
    videos = [s for s in info["streams"] if s["codec_type"] == "video" and
              not s.get("disposition", {}).get("attached_pic") and
              (args.stream is None or s["index"] == args.stream)]
    if not videos:
        parser.error("No matching video stream")
    stream = videos[0]
    stat = source.stat()
    key = dict(schema=SCHEMA, file=[stat.st_dev, stat.st_ino, stat.st_size, stat.st_mtime_ns,
                                  stat.st_ctime_ns], width=args.width, flow=args.flow,
               stream=stream["index"], cv=cv.__version__,
               ffmpeg=subprocess.check_output(["ffmpeg", "-version"], text=True).splitlines()[0])
    if args.reuse:
        cache = json.loads((args.reuse / "metrics.json").read_text())
        if key != cache["key"] or not (args.reuse / "previews.pack").is_file():
            parser.error("Cache is incomplete or incompatible with the source and analysis settings")
    args.output.mkdir()
    if args.reuse:
        import shutil
        shutil.copyfile(args.reuse / "previews.pack", args.output / "previews.pack")
        rows = cache["rows"]
        thumbs = cache["previews"]
    else:
        rows, thumbs = decode(source, stream, args.width, args.flow, args.output)
    write_json(args.output / "metrics.json", dict(key=key, rows=rows, previews=thumbs))
    measured = time.monotonic() - timer
    source_rate = stream.get("avg_frame_rate", "0/0")
    sections, nominal, varied, visual, predicted = evaluate(rows, args.max_period, source_rate)
    checksum_visual = sum(r["duplicate_evidence"] == "native_checksum_match" for r in rows)
    summary = dict(source=source.name, frames=len(rows), source_rate=source_rate,
                   nominal_interval=nominal, unusual_intervals=varied, visual=visual,
                   visual_checksum_repeats=checksum_visual, visual_near_repeats=visual-checksum_visual,
                   checksum_identical_pairs=sum(r["checksum_repeat"] for r in rows), predicted=predicted,
                   possible_blends=sum(r["possible_blend"] for r in rows),
                   scene_cuts=sum(r["cut"] for r in rows),
                   possible_timestamp_gaps=sum(r["timing"] == "gap_possible_missing_frame" for r in rows),
                   freeze_run_starts=sum(r["freeze"] > 0 and (i == 0 or not rows[i-1]["freeze"])
                                         for i, r in enumerate(rows)),
                   sections=sections,
                   conclusion="Duplicate evidence found" if visual else "No visually confirmed classical duplicates",
                   width=min(args.width, stream["width"]), flow=args.flow, reused=bool(args.reuse),
                   rate_mode="variable or discontinuous" if varied > 1 else "constant within tolerance",
                   measurement_seconds=round(measured, 3),
                   analysis_seconds=round(time.monotonic()-timer, 3),
                   python_peak_rss_kib=resource.getrusage(resource.RUSAGE_SELF).ru_maxrss,
                   child_peak_rss_kib=resource.getrusage(resource.RUSAGE_CHILDREN).ru_maxrss)
    with (args.output / "frames.csv").open("w", newline="", encoding="utf-8") as out:
        writer = csv.DictWriter(out, fieldnames=list(rows[0]))
        writer.writeheader()
        writer.writerows(rows)
    render(args.output, summary, rows, thumbs)
    summary["analysis_seconds"] = round(time.monotonic()-timer, 3)
    write_json(args.output / "summary.json", summary)
    print(json.dumps(summary, indent=2))


if __name__ == "__main__":
    main()
