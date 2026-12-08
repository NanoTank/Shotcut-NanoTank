# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Verify one frame-grid cadence and export the retained native images."""
from array import array
from fractions import Fraction
import hashlib
import json
from math import lcm
import subprocess
import time

import numpy as np

from artifacts import INTEGRITY, fingerprint, require, seal
from cadence_statistics import MIN_CONTRAST, contrast, luma_differences, phase_groups
from native import COLOR, NEUTRAL
from quick_analysis import MIN_MOTION, raster
from quick_decode import MediaError, Stream, rational, run, signature
from repair_plan import check_source, media_id

VERIFICATION = "nanotank.cadence.removal-verification"
PLAN = "nanotank.cadence.removal-plan"
APPROVAL = "nanotank.cadence.removal-approval"
INPUT = ["-protocol_whitelist", "file", "-format_whitelist",
         "mov,matroska,avi,mpegts,mpeg,flv,asf,ogg,mxf,nut,ivf"]
FFMPEG = ["ffmpeg", "-hide_banner", "-nostdin", "-nostats", "-n", "-v", "error", "-xerror"]
ENCODERS = {"libsvtav1", "av1_nvenc"}
FORMATS = {".mkv": "matroska", ".mp4": "mp4"}
PIXELS = {"yuv420p": 8, "yuv420p10le": 10}
STATIC_COLOR = {"Mastering display metadata", "Content light level metadata", "Display Matrix"}
VIDEO = "index,codec_name,width,height,pix_fmt,sample_aspect_ratio,r_frame_rate,start_pts,duration_ts,time_base"
FRAMES = "pts,best_effort_timestamp,duration,width,height,pix_fmt,interlaced_frame"


class RepairError(ValueError):
    def __init__(self, kind):
        self.kind = kind
        super().__init__(kind)


def ffprobe(path, *args):
    data = subprocess.run(["ffprobe", "-v", "error", *INPUT, *args, "-of", "json", str(path)],
                          stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, check=True)
    return json.loads(data.stdout)


def metadata(path, index):
    data = ffprobe(path, "-show_streams", "-show_entries",
                   f"stream={VIDEO},codec_type,sample_rate,channels,{','.join(COLOR)}:stream_side_data:stream_tags=DURATION")
    videos = [s for s in data["streams"] if s["codec_type"] == "video" and s["index"] == index]
    require(len(videos) == 1, "Selected video stream unavailable")
    return videos[0], [s for s in data["streams"] if s["codec_type"] == "audio"]


def timeline(path, video):
    data = ffprobe(path, "-threads", "4", "-select_streams", str(video["index"]), "-show_frames",
                   "-show_entries", f"frame={FRAMES}:frame_side_data")
    frames = data.get("frames", [])
    if not frames or any("pts" not in f or f["pts"] != f.get("best_effort_timestamp") for f in frames):
        raise RepairError("native_grid")
    if any(f.get("interlaced_frame") or any(f[k] != video[k] for k in ("width", "height", "pix_fmt"))
           for f in frames):
        raise RepairError("picture_format")
    tick = Fraction(video["time_base"])
    pts = tuple(f["pts"]*tick for f in frames)
    color = {fingerprint(d) for item in (video, *frames) for d in item.get("side_data_list", [])
             if d["side_data_type"] in STATIC_COLOR}
    return pts, frames[-1].get("duration", 0)*tick, color


def luma_series(source, video, count, progress):
    width = 320
    height = max(16, min(2*width, 2*round(width*video["height"]/video["width"]/2)))
    size = width*height
    values = array("f")
    next_update = time.monotonic()
    command = [*FFMPEG, "-threads", "4", "-noautorotate", *INPUT, "-i", str(source),
               "-map", f"0:{video['index']}", "-an", "-sn", "-dn", "-filter_threads", "1",
               "-vf", f"scale={width}:{height}:flags=area,format=gray", "-fps_mode", "passthrough",
               "-c:v", "rawvideo", "-threads:v", "1", "-f", "rawvideo", "pipe:1"]
    # Read a few frames at once and retain only the scalar differences between consecutive images.
    with subprocess.Popen(command, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL) as child:
        previous = b""
        try:
            while block := child.stdout.read(24*size):
                require(len(block) % size == 0, "Incomplete analysis frame")
                raw = previous + block
                frames = np.frombuffer(raw, np.uint8).reshape((-1, height, width))
                values.extend(luma_differences(frames))
                previous = block[-size:]
                if time.monotonic() >= next_update:
                    progress(phase="verifying_frames", evaluated_frames=len(values)+1, total_frames=count)
                    next_update = time.monotonic() + .5
            require(child.wait() == 0 and len(values) == count-1, "Frame probe and decoder disagree")
        finally:
            if child.poll() is None:
                child.kill()
                child.wait()
    return np.asarray(values)


def relative_evidence(values, period, phases):
    """Use neighboring original-position differences as the local motion reference."""
    indices = np.arange(1, len(values)+1)
    predicted = np.isin(indices % period, phases)
    originals = np.flatnonzero(~predicted)
    repeated = np.flatnonzero(predicted)
    if not len(repeated) or not len(originals):
        raise RepairError("no_evidence")
    offsets = np.searchsorted(originals, repeated)
    left = originals[np.maximum(offsets-1, 0)]
    right = originals[np.minimum(offsets, len(originals)-1)]
    low, high = np.minimum(values[left], values[right]), np.maximum(values[left], values[right])
    movement = low >= MIN_MOTION
    supported = movement & (values[repeated] <= (1-MIN_CONTRAST)/(1+MIN_CONTRAST)*low)
    conflict = movement & (values[repeated] >= .85*high)
    labels = np.select((supported, conflict), ("supported", "conflict"), default="inconclusive")
    counts = dict(supported=int(supported.sum()), conflicts=int(conflict.sum()),
                  inconclusive=int((~(supported | conflict)).sum()))

    # Check every block. A wrong phase that persists locally cannot be hidden by distant support.
    block = max(period*3, 240//period*period)
    for begin in range(0, len(values), block):
        end = begin+block
        groups = phase_groups(values[begin:end], indices[begin:end], period)
        if min(map(len, groups)) < 3 or np.quantile(values[begin:end], .9) < MIN_MOTION:
            continue
        medians = [np.median(group) for group in groups]
        if contrast(max(medians[p] for p in phases), min(medians[p] for p in range(period)
                                                         if p not in phases)) <= -MIN_CONTRAST:
            counts["conflicting_block"] = True
            break
    enough = counts["supported"] >= 3
    substantial = counts["conflicts"] >= max(2, (counts["supported"]+counts["conflicts"]+9)//10)
    accepted = enough and not (substantial or counts.get("conflicting_block"))
    status = "accepted" if accepted else "conflicting_cadence" if substantial or counts.get("conflicting_block") else "no_evidence"
    return repeated+1, labels, counts, status


def verify_source(source, diagnosis, progress):
    identity = signature(source)
    if tuple(diagnosis["signature"]) != identity:
        raise RepairError("source_changed")
    quick = diagnosis["report"]
    model, = quick["cadence"]["models"]
    period, phase = int(model["period"]), int(model["phase"])
    phases = [phase]
    for gap in model["gaps"][:-1]:
        phases.append((phases[-1]+gap) % period)
    require(0 < len(set(phases)) == len(phases) < period, "Invalid cadence")
    index = quick["stream"]["index"]
    progress(phase="reading_native_timestamps")
    video, _ = metadata(source, index)
    if video.get("pix_fmt") not in PIXELS or video["width"] % 2 or video["height"] % 2:
        raise RepairError("picture_format")
    pts, tail, color = timeline(source, video)
    rate = rational(quick["stream"]["declared_rate"])
    rate = rate if rate and 1 <= rate <= 240 else rational(quick["stream"]["container_average_rate"])
    tick = Fraction(video["time_base"])
    origin = Fraction(quick["stream"]["start_pts_seconds"])
    if not rate or pts[0] < 0:
        raise RepairError("native_grid")
    stream = Stream(index, video["codec_name"], video["width"], video["height"], tick, origin, None, rate, rate)
    positions = raster(pts, stream)
    if positions is None or positions[0] != 0:
        raise RepairError("native_grid")
    duration = pts[-1]-pts[0]+(tail or 1/rate)
    # A millisecond container clock may round the last input frame by up to one tick.
    if abs(duration-len(pts)/rate) <= tick:
        duration = len(pts)/rate
    progress(phase="verifying_frames", total_frames=len(pts))
    values = luma_series(source, video, len(pts), progress)
    indices, labels, counts, status = relative_evidence(values, period, phases)
    progress(phase="verifying_source_hash")
    digest = media_id(source)
    if signature(source) != identity:
        raise RepairError("source_changed")
    rows = [dict(index=int(i), pts=str(pts[i]), reason=str(label)) for i, label in zip(indices, labels)]
    return seal(VERIFICATION, dict(
        source=dict(bytes=identity[2], sha256=digest, video_stream=index, signature=list(identity)),
        status=status, evidence=counts, cadence=quick["cadence"], phases=phases, period=period,
        frames=len(pts), rows=rows if status == "accepted" else [],
        rate=str(rate), output_rate=str(rate*(period-len(phases))/period),
        start=str(pts[0]), duration=str(duration), source_tick=str(tick), bit_depth=PIXELS[video["pix_fmt"]], color=sorted(color)))


def make_plan(verified):
    require(verified["status"] == "accepted", "Verification did not approve the grid")
    fields = ("source", "cadence", "phases", "period", "frames", "rows", "rate", "output_rate",
              "start", "duration", "source_tick", "bit_depth", "evidence", "color")
    payload = {field: verified[field] for field in fields}
    output_frames = verified["frames"]-len(verified["rows"])
    step = 1/Fraction(verified["output_rate"])
    duration = Fraction(verified["duration"])
    first_duration = step
    last_duration = duration-(output_frames-1)*step
    if last_duration <= 0:
        # A leading partial cycle can contain an extra distinct picture. Keep it
        # and share the remaining display time between the two boundary frames.
        available = step+last_duration
        if available > 0:
            first_duration = min(1/Fraction(verified["rate"]), available/2)
            last_duration = available-first_duration
    require(output_frames >= 2 and 0 < last_duration <= 2*step, "Unrepresentable video boundary")
    length = first_duration+(output_frames-2)*step+last_duration
    return seal(PLAN, dict(payload, verification=verified[INTEGRITY], output_frames=output_frames,
                           output_duration=str(length), first_duration=str(first_duration),
                           last_duration=str(last_duration), boundary_delta=str(length-duration)))


def approve(plan):
    return seal(APPROVAL, dict(plan=plan[INTEGRITY], removal_count=len(plan["rows"])))


def command(source, output, plan, video, audio, encoder, quality):
    fmt = FORMATS[output.suffix.lower()]
    rate = Fraction(plan["output_rate"])
    start = Fraction(plan["start"])
    head, tail = Fraction(plan["first_duration"]), Fraction(plan["last_duration"])
    timescale = lcm(rate.numerator, start.denominator, head.denominator, tail.denominator)
    movie = lcm(timescale, *(Fraction(s["time_base"]).denominator for s in audio))
    require(timescale <= 2**31-1 and (fmt != "mp4" or movie <= 2**31-1), "Unsupported container time base")
    step, first = int(timescale/rate), int(start*timescale)
    head_ticks = int(head*timescale)
    last = first+head_ticks+(plan["output_frames"]-2)*step
    require(last < 2**52, "Unsupported exact timestamp range")
    repeats = "+".join(f"eq(mod(n\\,{plan['period']})\\,{phase})" for phase in plan["phases"])
    filters = (f"select=eq(n\\,0)+not({repeats}),settb=1/{timescale},"
               f"setpts={first}+N*{step}+if(N\\,{head_ticks-step}\\,0):strip_fps=1")
    depth = plan["bit_depth"]
    pixels = video["pix_fmt"] if encoder == "libsvtav1" or depth == 8 else "p010le"
    encoding = ["-preset", "8", "-crf", str(quality), "-svtav1-params", "lp=8"] if encoder == "libsvtav1" else [
        "-preset", "p5", "-rc", "vbr", "-cq", str(quality), "-b:v", "0"]
    colors = [value for key, option in COLOR.items() if video.get(key) not in NEUTRAL
              for value in (option, video[key])]
    container = (["-video_track_timescale", str(timescale), "-movie_timescale", str(movie),
                  "-use_editlist", "1", "-movflags", "+faststart"] if fmt == "mp4" else
                 ["-default_mode", "passthrough"])
    return [*FFMPEG, "-progress", "pipe:1", "-copyts", "-noautorotate", "-threads", "4", *INPUT,
            "-i", str(source), "-map", f"0:{video['index']}", "-map", "0:a?", "-map_metadata", "0",
            "-map_chapters", "0", "-vf", filters, "-fps_mode", "passthrough",
            "-enc_time_base:v", f"1/{timescale}", "-pix_fmt", pixels, "-c:v", encoder, *encoding,
            "-bsf:v", f"setts=duration=if(eq(PTS\\,{first})\\,{head_ticks}\\,"
            f"if(eq(PTS\\,{last})\\,{int(tail*timescale)}\\,{step}))",
            *colors, "-c:a", "copy", "-avoid_negative_ts", "disabled", *container, "-f", fmt, str(output)]


def audio_packets(path, audio):
    hashes = {s["index"]: hashlib.sha256() for s in audio}
    records = {s["index"]: array("q") for s in audio}
    if not audio:
        return []
    cmd = ["ffprobe", "-v", "error", *INPUT, "-select_streams", "a", "-show_packets",
           "-show_data_hash", "sha256", "-show_entries",
           "packet=stream_index,pts,duration,data_hash:packet_side_data=skip_samples,discard_padding",
           "-of", "compact=p=0", str(path)]
    with subprocess.Popen(cmd, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL) as child:
        try:
            for line in child.stdout:
                fields = dict(field.split(b"=", 1) for field in line.strip().split(b"|") if b"=" in field)
                if b"stream_index" not in fields:
                    continue
                i = int(fields[b"stream_index"])
                hashes[i].update(fields[b"data_hash"])
                records[i].extend((int(fields[b"pts"]), int(fields.get(b"duration", 0)),
                                   int(fields.get(b"skip_samples", 0)), int(fields.get(b"discard_padding", 0))))
            require(child.wait() == 0, "Audio packet inspection failed")
        finally:
            if child.poll() is None:
                child.kill()
                child.wait()
    return [(s, hashes[s["index"]].digest(), np.asarray(records[s["index"]]).reshape((-1, 4))) for s in audio]


def check_audio(source, output, original, exported):
    before, after = audio_packets(source, original), audio_packets(output, exported)
    if len(before) != len(after):
        raise RepairError("audio_copy")
    for (a, a_hash, a_pts), (b, b_hash, b_pts) in zip(before, after):
        unit_a, unit_b = Fraction(a["time_base"]), Fraction(b["time_base"])
        clock = lcm(unit_a.denominator, unit_b.denominator)
        ticks_a, ticks_b = int(unit_a*clock), int(unit_b*clock)
        if (a_hash != b_hash or a_pts.shape != b_pts.shape or
                any(a.get(k) != b.get(k) for k in ("codec_name", "sample_rate", "channels")) or
                not np.array_equal(a_pts[:, 2:], b_pts[:, 2:]) or
                np.any(np.abs(a_pts[:, :2]*ticks_a-b_pts[:, :2]*ticks_b) > ticks_a+ticks_b)):
            raise RepairError("audio_copy")


def sar(video):
    return rational(video.get("sample_aspect_ratio", "").replace(":", "/")) or Fraction(1)


def export(source, output, plan, approval, encoder, quality, progress):
    require(approval["plan"] == plan[INTEGRITY] and approval["removal_count"] == len(plan["rows"]),
            "The complete plan must be approved")
    require(output.suffix.lower() in FORMATS and not output.exists() and not output.is_symlink(),
            "Use a new MKV or MP4 output")
    require(encoder in ENCODERS and 1 <= quality <= 63, "Unsupported AV1 configuration")
    identity = signature(source)
    progress(phase="checking_source_identity")
    check_source(source, plan["source"])
    video, audio = metadata(source, plan["source"]["video_stream"])
    progress(phase="encoding_repair", percent=0)
    pending = bytearray()

    def update(block):
        pending.extend(block)
        lines = pending.split(b"\n")
        pending[:] = lines.pop()
        for line in lines:
            if line.startswith(b"frame="):
                done = int(line.partition(b"=")[2])
                progress(phase="encoding_repair", percent=min(99, done*100//plan["output_frames"]))

    try:
        run(command(source, output, plan, video, audio, encoder, quality), update, lambda _: None,
            lambda: None, float("inf"), share_process_group=True)
    except MediaError as error:
        raise RepairError("encode") from error
    progress(phase="validating_repair", percent=None)
    rendered, output_audio = metadata(output, 0)
    pts, tail, color = timeline(output, rendered)
    unit = Fraction(rendered["time_base"])
    start, rate = Fraction(plan["start"]), Fraction(plan["output_rate"])
    head = Fraction(plan["first_duration"])
    if (rendered.get("codec_name") != "av1" or len(pts) != plan["output_frames"]
            or any(abs(stamp-start-(head+(i-1)/rate if i else 0)) > unit for i, stamp in enumerate(pts))
            or any(rendered[k] != video[k] for k in ("width", "height", "pix_fmt")) or sar(rendered) != sar(video)
            or sorted(color) != plan["color"]
            or any(video.get(k) not in NEUTRAL and rendered.get(k) != video[k] for k in COLOR)):
        raise RepairError("output_check")
    # Match the muxed end to the plan within its clock or the final display interval.
    # MKV can report a rounded default packet duration even when the stream tag has the exact end.
    duration_tag = rendered.get("tags", {}).get("DURATION")
    if duration_tag and output.suffix.lower() == ".mkv":
        h, m, seconds = duration_tag.split(":")
        end = 3600*int(h)+60*int(m)+Fraction(seconds)
    else:
        end = pts[-1]+tail
    delta = end-start-Fraction(plan["duration"])
    if abs(end-start-Fraction(plan["output_duration"])) > unit:
        raise RepairError("output_check")
    check_audio(source, output, audio, output_audio)
    if signature(source) != identity:
        raise RepairError("source_changed")
    return dict(audio_tracks=len(audio), audio_indices=[s["index"] for s in audio], frames=len(pts), duration=str(end-start), boundary_delta=str(delta),
                timeline_allowed=abs(delta) <= unit and pts[0] == start == 0 and head == 1/rate)
