# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Bounded, cancellable reads of native presentation windows."""
from dataclasses import dataclass
from fractions import Fraction
import json
from math import ceil
import os
from pathlib import Path
import re
import selectors
import signal
import subprocess
import time

import numpy as np


FRAME = re.compile(rb"\bn:\s*(\d+)\s+pts:\s*(-?\d+)\b")
CHECKSUM = re.compile(rb"\bplane_checksum:\[([^\]]+)\]")
TIME_BASE = re.compile(rb"\bconfig in time_base:\s*(\d+/\d+)")


class MediaError(RuntimeError):
    pass


def run(command, stdout, stderr, heartbeat, timeout, *, share_process_group=False):
    deadline = time.monotonic() + timeout
    with subprocess.Popen(command, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
                          stderr=subprocess.PIPE, start_new_session=not share_process_group) as child:
        try:
            with selectors.DefaultSelector() as selector:
                selector.register(child.stdout, selectors.EVENT_READ, stdout)
                selector.register(child.stderr, selectors.EVENT_READ, stderr)
                while selector.get_map():
                    if time.monotonic() >= deadline:
                        raise MediaError("Media tool timed out")
                    for key, _ in selector.select(.2):
                        block = os.read(key.fd, 65536)
                        if block:
                            key.data(block)
                        else:
                            selector.unregister(key.fileobj)
                    heartbeat()
            if child.wait(timeout=max(.1, deadline-time.monotonic())):
                raise MediaError(f"{command[0]} could not read the selected video")
        finally:
            if child.poll() is None:
                try:
                    if share_process_group:
                        child.terminate()
                    else:
                        os.killpg(child.pid, signal.SIGTERM)
                    child.wait(timeout=.5)
                except subprocess.TimeoutExpired:
                    if share_process_group:
                        child.kill()
                    else:
                        os.killpg(child.pid, signal.SIGKILL)
                    child.wait()
                except ProcessLookupError:
                    child.wait()


def rational(value):
    try:
        return Fraction(value)
    except (TypeError, ValueError, ZeroDivisionError):
        return None


@dataclass(frozen=True)
class Stream:
    index: int
    codec: str
    width: int
    height: int
    time_base: Fraction
    start: Fraction
    duration: Fraction | None
    declared_rate: Fraction | None
    average_rate: Fraction | None

    @property
    def raster_rate(self):
        return next((r for r in (self.declared_rate, self.average_rate) if r and 1 <= r <= 240),
                    Fraction(30))


def signature(path: Path):
    info = path.stat()
    return info.st_dev, info.st_ino, info.st_size, info.st_mtime_ns, info.st_ctime_ns


def probe(path, heartbeat, stream_index=None, *, share_process_group=False):
    selector = str(stream_index) if stream_index is not None else "V:0"
    output = bytearray()
    fields = "index,codec_name,width,height,time_base,start_pts,start_time,duration_ts,duration,r_frame_rate,avg_frame_rate"
    run(["ffprobe", "-v", "error", "-protocol_whitelist", "file", "-probesize", "2097152",
         "-analyzeduration", "2000000", "-select_streams", selector, "-show_streams", "-show_format",
         "-show_entries", f"stream={fields}:format=start_time,duration", "-of", "json", str(path)],
        output.extend, lambda _: None, heartbeat, 8, share_process_group=share_process_group)
    data = json.loads(output)
    if not data.get("streams"):
        raise MediaError("No playable video stream")
    video, container = data["streams"][0], data["format"]
    if not video.get("width") or not video.get("height"):
        raise MediaError("The video stream has no usable dimensions")
    tick = rational(video.get("time_base"))
    if not tick or tick <= 0:
        raise MediaError("The video stream has no usable native time base")
    start = rational(video.get("start_pts"))
    lengths = (rational(video.get("duration_ts")), rational(video.get("duration")),
               rational(container.get("duration")))
    starts = (start*tick if start is not None else None, rational(video.get("start_time")),
              rational(container.get("start_time")))
    start = next((value for value in starts if value is not None), Fraction(0))
    lengths = (lengths[0]*tick if lengths[0] is not None else None, *lengths[1:])
    duration = next((value for value in lengths if value is not None and value > 0), None)
    return Stream(video["index"], video.get("codec_name", "unknown"), video["width"], video["height"], tick,
                  start, duration, rational(video.get("r_frame_rate")), rational(video.get("avg_frame_rate")))


@dataclass(frozen=True)
class Frames:
    pts: tuple[Fraction, ...]
    checksums: tuple[bytes, ...]
    gray: np.ndarray
    decoded: int
    preroll: int
    seconds: float


def decode(path, stream, start, count, width, threads, update, heartbeat, *, stop=None, hardware=False,
           share_process_group=False):
    height = max(16, min(2*width, 2*round(width*stream.height/stream.width/2)))
    # The first showinfo counts frames actually delivered by the decoder, including GOP preroll.
    # The second reads native plane checksums and PTS only for the selected presentation window.
    limit = count + 720
    first_tick = ceil(start/stream.time_base)
    end = f"trim=end_pts={ceil(stop/stream.time_base)}," if stop is not None else ""
    filters = (f"showinfo@decoded=checksum=0,trim=end_frame={limit},{end}"
               f"select=gte(pts\\,{first_tick}),trim=end_frame={count},showinfo@sample,"
               f"scale={width}:{height}:flags=area,format=gray")
    seek = start.numerator*1000000//start.denominator
    command = ["ffmpeg", "-hide_banner", "-nostdin", "-nostats", "-loglevel", "info",
               "-protocol_whitelist", "file", "-copyts", "-noautorotate", "-threads", str(threads),
               "-filter_threads", "1"]
    if hardware:
        # Request host frames in the decoder's native pixel format for the same CPU features.
        command += ["-hwaccel", "cuda"]
    # For the initial sample let the demuxer deliver the beginning, including negative PTS.
    if start > stream.start:
        command += ["-seek_timestamp", "1", "-ss", f"{seek}us", "-noaccurate_seek"]
    command += ["-i", str(path), "-map", f"0:{stream.index}", "-an", "-sn", "-dn", "-vf", filters,
                "-fps_mode", "passthrough", "-frames:v", str(count), "-c:v", "rawvideo", "-threads:v",
                "1", "-f", "rawvideo", "pipe:1"]

    raw, log = bytearray(), bytearray()
    pts, checksums = [], []
    decoded = preroll = 0
    pixel_format = None
    invalid_frames = False
    begun = time.monotonic()

    def parse(block):
        nonlocal decoded, preroll, pixel_format, invalid_frames
        log.extend(block)
        lines = log.split(b"\n")
        log[:] = lines.pop()
        for line in lines:
            if not line.startswith((b"[showinfo@decoded ", b"[showinfo@sample ")):
                continue
            if match := TIME_BASE.search(line):
                if Fraction(match[1].decode()) != stream.time_base:
                    raise MediaError("Filter time base differs from native video time base")
            if match := FRAME.search(line):
                stamp = int(match[2])
                if line.startswith(b"[showinfo@decoded "):
                    decoded += 1
                    preroll += stamp < first_tick
                    continue
                if match[2] == b"-9223372036854775808":
                    invalid_frames = True
                    continue
                checksum = CHECKSUM.search(line)
                geometry = re.search(rb"\bfmt:(\S+).*?\bs:(\d+x\d+).*?\bi:(\S+)", line)
                if not checksum or not geometry or geometry[3] != b"P":
                    invalid_frames = True
                    continue
                pixel_format = pixel_format or geometry.groups()
                invalid_frames |= pixel_format != geometry.groups()
                pts.append(stamp * stream.time_base)
                checksums.append(checksum[1])
        update(decoded, preroll, len(raw)//(width*height))

    run(command, raw.extend, parse, heartbeat, 20, share_process_group=share_process_group)
    update(decoded, preroll, len(raw)//(width*height))
    if invalid_frames or any(b <= a for a, b in zip(pts, pts[1:])):
        raise MediaError("The sample lacks consistent progressive frames with native timestamps")
    if len(raw) != len(pts)*width*height or any(t < start or (stop is not None and t >= stop) for t in pts):
        raise MediaError("Native timestamps and sample images disagree")
    gray = np.frombuffer(raw, np.uint8).reshape((len(pts), height, width))
    return Frames(tuple(pts), tuple(checksums), gray, decoded, preroll, time.monotonic()-begun)
