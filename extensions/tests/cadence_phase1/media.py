# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Run FFmpeg, verify actual PTS and record frame selection at each fps stage."""
from collections import Counter, deque
from fractions import Fraction
import hashlib
import json
from pathlib import Path
import re
import sys

from scene import CLOCK, HEIGHT, WIDTH

NTSC = Fraction(30_000, 1001)
FILM = Fraction(24_000, 1001)
CLOCK_BASE = Fraction(1, CLOCK)
FFMPEG = ["ffmpeg", "-hide_banner", "-nostdin", "-nostats", "-y", "-filter_threads", "2",
          "-filter_complex_threads", "2"]
VIDEO = ["-c:v", "ffv1", "-level", "3", "-coder", "0", "-g", "1",
         "-slicecrc", "0", "-slices", "4", "-threads:v", "4"]
TIMING = ["-fps_mode", "passthrough", "-enc_time_base:v", f"1:{CLOCK}"]


def require(condition, message):
    if not condition:
        raise ValueError(message)


def write_json(path, data):
    path.write_text(json.dumps(data, separators=(",", ":"), allow_nan=False) + "\n",
                    encoding="utf-8")


def sha256(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def run(work, command, *, log=None, timing=None):
    if timing is not None:
        command = ["/usr/bin/time", "-o", str(timing), "-f", "%e %U %S %M", *command]
    if log is None:
        result = work.run(command, capture_output=True, timeout=3600)
    else:
        with log.open("wb") as stream:
            result = work.run(command, stdout=stream, stderr=stream, timeout=3600)
    if result.returncode:
        # Keep process output in the owned workspace. Paths from third-party tools
        # can identify a local machine and are omitted from the public exception.
        if log is None:
            (work.path / "process-error.log").write_bytes(result.stderr)
        raise RuntimeError(f"{Path(command[0]).name} exited with status {result.returncode}")
    return result.stdout


def resources(path):
    wall, user, system, rss = path.read_text().split()
    return dict(wall_s=float(wall), cpu_user_s=float(user), cpu_system_s=float(system),
                peak_rss_kib=int(rss), gpu_used=False)


def probe(work, path, selector, entries):
    return json.loads(run(work, ["ffprobe", "-v", "error", "-select_streams", selector,
                                "-show_streams", "-show_frames", "-show_format",
                                "-show_entries", entries, "-of", "json", str(path)]))


def video_info(work, path):
    result = probe(work, path, "v:0", "stream=time_base,r_frame_rate,codec_name,pix_fmt,width,height,bit_rate:"
                   "frame=pts,best_effort_timestamp,duration:format=duration")
    stream = result["streams"][0]
    base = Fraction(stream["time_base"])
    frames = result["frames"]
    pts = [int(f["pts"]) * base for f in frames]
    require(bool(pts) and all(f["pts"] == f["best_effort_timestamp"] for f in frames)
            and all(b > a for a, b in zip(pts, pts[1:])), "Missing or non-monotonic native video PTS")
    duration = int(frames[-1].get("duration", 0)) * base
    return stream, pts, duration, Fraction(result["format"]["duration"])


def verify_pts(work, path, ticks):
    stream, pts, tail, container_end = video_info(work, path)
    require(pts == [tick * CLOCK_BASE for tick in ticks], f"Unexpected native PTS in {path.name}")
    require((stream["width"], stream["height"], stream["pix_fmt"]) == (WIDTH, HEIGHT, "yuv420p"),
            f"Unexpected frame format in {path.name}")
    return {"pts_clock": CLOCK, "video_end": str(pts[-1] + tail),
            "container_duration": str(container_end), "time_base": stream["time_base"],
            "video_bit_rate_bps": int(stream["bit_rate"]) if "bit_rate" in stream else None,
            "interval_counts_ticks": dict(sorted(Counter(b-a for a, b in zip(ticks, ticks[1:])).items()))}


def expression(ticks, first=0):
    """Balanced expression for discrete, irregular PTS assignment in settb units."""
    if len(ticks) == 1:
        return str(ticks[0])
    cut = len(ticks) // 2
    return f"if(lt(N\\,{first+cut})\\,{expression(ticks[:cut], first)}\\,{expression(ticks[cut:], first+cut)})"


def direct(work, path, ticks, rate, audio, *, variable=False):
    schedule = work.path / f"{path.stem}.pts"
    schedule.write_text("\n".join(map(str, ticks)), encoding="ascii")
    filters = []
    if variable:
        graph = work.path / f"{path.stem}.filter"
        graph.write_text(f"settb=1/{CLOCK},setpts={expression(ticks)}", encoding="ascii")
        filters = ["-filter_script:v", str(graph)]
    command = [*FFMPEG, "-v", "error", "-f", "rawvideo", "-pixel_format", "yuv420p",
               "-video_size", f"{WIDTH}x{HEIGHT}", "-framerate", str(rate), "-i", "pipe:0",
               "-i", str(audio), "-map", "0:v:0", "-map", "1:a:0", *filters,
               *VIDEO, *TIMING, "-c:a", "pcm_s16le", str(path)]
    run(work, [sys.executable, "-B", str(Path(__file__).with_name("scene.py")),
               str(schedule), *command], timing=work.path / f"{path.stem}.time")
    return verify_pts(work, path, ticks)


def h264(work, source, output, ticks, variant):
    video_rate, audio_rate = {"high": ("8M", "192k"), "low": ("550k", "96k")}[variant]
    # The scene compresses well. Use bounded CBR (with filler) for the high
    # case so it exercises a materially higher bitstream rate as well as QP.
    rate_control = ["-minrate", video_rate] if variant == "high" else []
    # ABR with frame threading changed packets between repeated runs.
    x264 = "lookahead-threads=1:sliced-threads=0"
    if variant == "high":
        x264 += ":filler=1"
    run(work, [*FFMPEG, "-v", "error", "-copyts", "-threads:v", "4", "-i", str(source),
               "-map", "0:v:0", "-map", "0:a:0", "-c:v", "libx264", "-threads:v", "1",
               "-x264-params", x264,
               "-preset", "veryfast", "-b:v", video_rate, "-maxrate", video_rate,
               "-bufsize", video_rate, *rate_control, "-g", "60", "-bf", "2", *TIMING,
               "-video_track_timescale", str(CLOCK), "-c:a", "aac", "-b:a", audio_rate,
               str(output)], timing=work.path / f"{output.stem}.time")
    info = verify_pts(work, output, ticks)
    measured = info["video_bit_rate_bps"]
    require(measured is not None and (measured >= 7_000_000 if variant == "high" else measured < 700_000),
            f"Unexpected measured {variant} bitrate in {output.name}")
    return info


SHOWINFO = re.compile(r"\[Parsed_showinfo_(\d+) [^\]]+\]")
FRAME_STAMP = re.compile(r"\bn:\s*(\d+)\s+pts:\s*(-?\d+)")
CHECKSUM = re.compile(r"\bchecksum:([0-9A-F]{8})")
DECIMATE = re.compile(r"\b(keep|drop) pts:(-?\d+) pts_time:\S+ drop_count:")
READ = re.compile(r"Read frame with in pts (-?\d+), out pts (-?\d+)")
DROP = re.compile(r"Dropping frame with pts (-?\d+)")
DUP = re.compile(r"Duplicated frame with pts (-?\d+) \d+ times")
WRITE = re.compile(r"Writing frame with pts (-?\d+) to pts (-?\d+)")


def frame_selection(log, before, after, *, decimate):
    inputs, outputs, reads, decisions = [], [], [], []
    selected, output_pts = [], []
    buffer = deque()
    used = set()
    pending_stamps = {}
    for line in log.splitlines():
        if match := SHOWINFO.search(line):
            index = match[1]
            frames = inputs if index == "0" else outputs
            if stamp := FRAME_STAMP.search(line, match.end()):
                number, pts = map(int, stamp.groups())
                require(number == len(frames) and index not in pending_stamps,
                        "Incomplete showinfo frame sequence")
                pending_stamps[index] = pts
            if checksum := CHECKSUM.search(line, match.end()):
                require(index in pending_stamps, "showinfo checksum without a frame number")
                frames.append((pending_stamps.pop(index), checksum[1]))
        if decimate and (match := DECIMATE.search(line)):
            decisions.append((match[1], int(match[2])))
        if "[Parsed_fps_" not in line:
            continue
        if match := READ.search(line):
            if len(buffer) == 2:
                require(buffer.popleft()[0] in used, "Unaccounted frame left the fps buffer")
            pts, rounded = map(int, match.groups())
            buffer.append((len(reads), rounded))
            reads.append(pts)
        elif match := DROP.search(line) or DUP.search(line):
            index, rounded = buffer.popleft()
            require(rounded == int(match[1]), "Unaccounted fps buffer removal")
        elif match := WRITE.search(line):
            if len(buffer) == 2 and buffer[0][1] != int(match[1]):
                require(buffer.popleft()[0] in used, "Unaccounted frame at fps output")
            index, rounded = buffer[0]
            require(rounded == int(match[1]), "Unaccounted fps selection")
            used.add(index)
            selected.append(index)
            output_pts.append(int(match[2]))
    require(bool(inputs) and not pending_stamps, "Incomplete showinfo trace")
    if decimate:
        require([pts for _, pts in decisions] == [pts for pts, _ in inputs],
                "mpdecimate trace does not cover every input PTS")
        kept = [i for i, (decision, _) in enumerate(decisions) if decision == "keep"]
    else:
        kept = list(range(len(inputs)))
    require(reads == [inputs[i][0] for i in kept], "fps read PTS disagree with upstream frames")
    mapping = [kept[index] for index in selected]
    require(output_pts == [pts for pts, _ in outputs]
            and [inputs[i][1] for i in mapping] == [checksum for _, checksum in outputs],
            "fps selection disagrees with actual output pixel checksums or PTS")
    return ([pts * before for pts, _ in inputs], [pts * after for pts in output_pts],
            mapping, sorted(set(range(len(inputs))) - set(kept)))


def convert(work, source, output, rate=NTSC, *, decimate=False, source_info=None):
    before = source_info if source_info is not None else video_info(work, source)
    log = work.path / "conversion.trace"
    timing = work.path / "conversion.time"
    filters = f"showinfo,{('mpdecimate,' if decimate else '')}fps={rate},showinfo"
    run(work, [*FFMPEG, "-v", "debug", "-copyts", "-threads:v", "4", "-i", str(source),
               "-map", "0:v:0", "-map", "0:a:0", "-vf", filters, *VIDEO, *TIMING,
               "-c:a", "pcm_s16le", str(output)], log=log, timing=timing)
    trace_in, trace_out, mapping, dropped = frame_selection(
        log.read_text(errors="replace"), Fraction(before[0]["time_base"]), 1 / rate, decimate=decimate)
    after = video_info(work, output)
    require(trace_in == before[1] and trace_out == after[1],
            f"ffprobe disagrees with FFmpeg filter trace for {output.name}")
    return after, mapping, dropped, resources(timing)
