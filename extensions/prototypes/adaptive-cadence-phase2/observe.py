# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Decode presentation-order images and collect bounded-window motion evidence."""
from collections import deque
from fractions import Fraction
import json
import re
import subprocess
import tempfile

import cv2 as cv
import numpy as np

WIDTH, HEIGHT = 480, 272
COLUMNS, ROWS = 15, 8
RADIUS = 5
NATIVE_STAMP = re.compile(rb"\bn:\s*(\d+)\s+pts:\s*(-?\d+)\b")
NATIVE_HASH = re.compile(rb"\bchecksum:([A-F0-9]{8})\b")


def probe(path, stream_index=None, *, native_metadata=None):
    selector = str(stream_index) if stream_index is not None else "V:0"
    stream_fields = "index,time_base,width,height,sample_aspect_ratio"
    frame_fields = "pts,best_effort_timestamp,duration,interlaced_frame,width,height"
    format_fields = "format_name,start_time,duration"
    command = ["ffprobe", "-v", "error", "-select_streams", selector, "-show_frames", "-show_streams"]
    if native_metadata is not None:
        stream_fields += (",codec_name,pix_fmt,display_aspect_ratio,color_range,color_space,color_transfer,"
                          "color_primaries,chroma_location,field_order,r_frame_rate,avg_frame_rate,start_pts,duration_ts")
        command += ["-show_format"]
    entries = f"stream={stream_fields}:frame={frame_fields}"
    if native_metadata is not None:
        entries += f":format={format_fields}"
    command += ["-show_entries", entries, "-of", "json", str(path)]
    meta = json.loads(subprocess.check_output(command))
    if not meta.get("streams") or not meta.get("frames"):
        raise ValueError("The selected video stream has no frames")
    stream = meta["streams"][0]
    unit = Fraction(stream["time_base"])
    frames = meta["frames"]
    if not frames or any("pts" not in f or f["pts"] != f.get("best_effort_timestamp") for f in frames):
        raise ValueError("Video requires native presentation timestamps")
    pts = [int(f["pts"])*unit for f in frames]
    if any(a >= b for a, b in zip(pts, pts[1:])):
        raise ValueError("Non-monotonic native video PTS")
    raw_durations = [int(f.get("duration", 0))*unit for f in frames]
    # Internal display spans come from PTS. Packet durations can be nominal even for VFR.
    spans = [b-a for a, b in zip(pts, pts[1:])] + [raw_durations[-1] or None]
    fixed_geometry = all((f["width"], f["height"]) == (stream["width"], stream["height"])
                         and not f.get("interlaced_frame") for f in frames)
    audio = json.loads(subprocess.check_output(
        ["ffprobe", "-v", "error", "-select_streams", "a", "-show_streams", "-show_entries",
         "stream=index,codec_name,time_base,start_pts,duration_ts,sample_rate", "-of", "json", str(path)]
    )).get("streams", [])
    if native_metadata is not None:
        native_metadata.update(video={key:stream[key] for key in stream_fields.split(',') if key in stream},
                               container={key:meta['format'][key] for key in format_fields.split(',')
                                          if key in meta['format']},
                               decoded_frame_durations=[str(f['duration']) if 'duration' in f else None
                                                        for f in frames])
    return pts, spans, unit, fixed_geometry, audio, int(stream["index"])


def image(frame):
    gray = cv.resize(frame, (WIDTH//2, HEIGHT//2), interpolation=cv.INTER_AREA)
    coarse = cv.resize(gray, (WIDTH//4, HEIGHT//4), interpolation=cv.INTER_AREA)
    hist = cv.calcHist([gray], [0], None, [32], [0, 256]) / gray.size
    return frame, gray, coarse, hist


def tiles(values):
    return cv.resize(values.astype(np.float32), (COLUMNS, ROWS), interpolation=cv.INTER_AREA).ravel()


def pair(before, after):
    difference = cv.absdiff(before[1], after[1])
    coarse = cv.absdiff(before[2], after[2])
    return dict(raw=tiles(difference), coarse=tiles(coarse), exact=np.array_equal(before[0], after[0]),
                cut=bool(difference.mean()>20 and
                         cv.compareHist(before[3], after[3], cv.HISTCMP_BHATTACHARYYA)>.27),
                global_difference=float(difference.mean()))


def structural(before, after, selection):
    """Tilewise SSIM residual on the half-size analysis view."""
    a, b = before[1].astype(np.float32), after[1].astype(np.float32)
    smooth = lambda field: cv.GaussianBlur(field, (7, 7), 1.25)
    ma, mb = smooth(a), smooth(b)
    va, vb, cov = smooth(a*a)-ma*ma, smooth(b*b)-mb*mb, smooth(a*b)-ma*mb
    ssim = ((2*ma*mb+6.5025)*(2*cov+58.5225))/((ma*ma+mb*mb+6.5025)*(va+vb+58.5225))
    return float(np.mean(tiles(1-ssim)[selection]))


def speeds(before, after, selection):
    """Displacements of verified point tracks, at 480px analysis resolution."""
    mask = np.zeros((ROWS, COLUMNS), dtype=np.uint8)
    mask.flat[selection] = 255
    mask = cv.resize(mask, (WIDTH, HEIGHT), interpolation=cv.INTER_NEAREST)
    a, b = before[0], after[0]
    points = cv.goodFeaturesToTrack(a, 100, .003, 5, mask=mask)
    if points is None:
        return None, 0
    moved, forward, _ = cv.calcOpticalFlowPyrLK(a, b, points, None)
    if moved is None:
        return None, 0
    returned, backward, _ = cv.calcOpticalFlowPyrLK(b, a, moved, None)
    if returned is None:
        return None, 0
    keep = (forward.ravel() & backward.ravel()).astype(bool)
    keep &= np.linalg.norm(returned-points, axis=2).ravel()<.85
    displacement = np.linalg.norm(moved-points, axis=2).ravel()[keep]
    return (float(np.percentile(displacement, 85)) if len(displacement)>=6 else None,
            int(len(displacement)))


def local_rows(window, focus, pts, nominal):
    rows = list(window)
    index, frame, current = rows[focus]
    if index == 0:
        return dict(cut=False, exact=False)
    before = rows[focus-1][1]
    energy = float(np.sort(current["coarse"])[-8:].mean())
    result = dict(cut=current["cut"], exact=current["exact"], energy=energy,
                  global_difference=current["global_difference"])
    if current["cut"]:
        return result
    left, right = [], []
    for side, offsets in ((left, range(focus-1, 0, -1)), (right, range(focus+1, len(rows)))):
        for j in offsets:
            k, _, neighbor = rows[j]
            if neighbor["cut"]:
                break
            side.append((j, k, neighbor))
    if not left or not right:
        return result

    # Compare in the same regions, with references on both sides. A small
    # foreground object should compete with its own recent motion, not the background.
    def normalized(k, values):
        return values * float(nominal / (pts[k]-pts[k-1]))

    def context(side, scale):
        values = np.stack([normalized(k, d[scale]) for _, k, d in side])
        return np.quantile(values, .7, axis=0)

    left_coarse, right_coarse = context(left, "coarse"), context(right, "coarse")
    active = np.minimum(left_coarse, right_coarse)
    cells = np.argsort(active)[-8:]
    raw_benchmark = min(float(context(left, "raw")[cells].mean()),
                        float(context(right, "raw")[cells].mean()))
    coarse_benchmark = float(active[cells].mean())
    d0 = float(normalized(index, current["raw"])[cells].mean())
    d1 = float(normalized(index, current["coarse"])[cells].mean())
    ratio = d1 / max(.05, coarse_benchmark)
    # Adjacent comparisons deliberately avoid a global origin-rate assumption.
    def reference_pair(side):
        ranked = sorted(side, key=lambda x: normalized(x[1], x[2]["coarse"])[cells].mean())
        return ranked[-2 if len(ranked)>=3 else -1][0]

    j_left, j_right = reference_pair(left), reference_pair(right)
    prev_delta = float(normalized(index-1, left[0][2]["coarse"])[cells].mean())
    next_delta = float(normalized(index+1, right[0][2]["coarse"])[cells].mean())
    result.update(raw=d0, coarse=d1,
                  ratio=ratio, raw_ratio=d0/max(.05, raw_benchmark), neighbors=coarse_benchmark,
                  prev_delta=prev_delta, next_delta=next_delta)
    if current["exact"] or coarse_benchmark<.40 or ratio>.78:
        return result
    # Structural similarity and flow are reserved for a credible, imperfect match.
    structural_delta = structural(before, frame, cells)
    reference_structural = min(structural(rows[j-1][1], rows[j][1], cells) for j in (j_left, j_right))
    result.update(ssim_delta=structural_delta,
                  ssim_ratio=structural_delta/max(.0003, reference_structural))
    if ratio > .1 or result["ssim_ratio"] > .12 or d1 > .35:
        flow, count = speeds(before, frame, cells)
        sides = []
        for j in (j_left, j_right):
            velocity, _ = speeds(rows[j-1][1], rows[j][1], cells)
            k = rows[j][0]
            if velocity is not None:
                sides.append(velocity * float(nominal/(pts[k]-pts[k-1])))
        result.update(flow=flow, tracks=count, flow_reference=min(sides) if len(sides)==2 else None)
    return result


def decode(path, pts, base, ordinal, progress=None):
    command = ["ffmpeg", "-hide_banner", "-nostdin", "-nostats", "-v", "info", "-copyts",
               "-noautorotate", "-threads", "4", "-filter_threads", "1", "-i", str(path),
               "-map", f"0:{ordinal}",
               "-vf", f"showinfo,scale={WIDTH}:{HEIGHT}:flags=area,format=gray",
               "-an", "-sn", "-dn", "-fps_mode", "passthrough", "-c:v", "rawvideo",
               "-threads:v", "1", "-f", "rawvideo", "pipe:1"]
    dt = [b-a for a, b in zip(pts, pts[1:])]
    nominal = sorted(dt)[len(dt)//2] if dt else Fraction(1, 30)
    measured = []
    window = deque()
    with tempfile.TemporaryFile() as log, subprocess.Popen(
            command, stdout=subprocess.PIPE, stderr=log) as process:
        previous = None
        index = 0
        while raw := process.stdout.read(WIDTH*HEIGHT):
            if len(raw) != WIDTH*HEIGHT:
                raise ValueError("Truncated decoded image")
            frame = image(np.frombuffer(raw, np.uint8).reshape((HEIGHT, WIDTH)))
            window.append((index, frame, pair(previous, frame) if previous is not None else None))
            previous = frame
            index += 1
            if progress and index % 16 == 0:
                progress(decoded_frames=index, evaluated_frames=len(measured), total_frames=len(pts))
            if len(window) >= 2*RADIUS+1:
                if not measured:
                    measured.extend(local_rows(window, i, pts, nominal) for i in range(RADIUS))
                measured.append(local_rows(window, RADIUS, pts, nominal))
                window.popleft()
        if process.wait():
            raise RuntimeError("FFmpeg analysis decode failed")
        if index != len(pts):
            raise ValueError("Video decode and ffprobe counts disagree")
        tail = len(measured) - window[0][0]
        measured.extend(local_rows(window, i, pts, nominal) for i in range(tail, len(window)))
        log.seek(0)
        timeline = []
        checksums = []
        for line in log:
            if b"[Parsed_showinfo_" not in line:
                continue
            if m := NATIVE_STAMP.search(line):
                if int(m[1]) != len(timeline):
                    raise ValueError("Discontinuous decoded presentation order")
                timeline.append(int(m[2])*base)
            if m := NATIVE_HASH.search(line):
                checksums.append(m[1])
        if timeline != pts or len(checksums) != len(pts):
            raise ValueError("FFmpeg decode does not match probed presentation timestamps")
        for i, row in enumerate(measured):
            row["native_match"] = i>0 and checksums[i]==checksums[i-1]
    if progress:
        progress(decoded_frames=index, evaluated_frames=len(measured), total_frames=len(pts))
    return measured, nominal
