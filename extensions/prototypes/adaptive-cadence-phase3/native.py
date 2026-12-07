# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Native presentation metadata, lossless frame transport and output verification."""
from dataclasses import dataclass
from fractions import Fraction
import hashlib
import json
import math
from pathlib import Path
import re
import subprocess

FFMPEG = ["ffmpeg", "-hide_banner", "-nostdin", "-nostats", "-n"]
COLOR = {
    "color_range": "-color_range", "color_space": "-colorspace",
    "color_primaries": "-color_primaries", "color_transfer": "-color_trc",
    "chroma_location": "-chroma_sample_location",
}
NEUTRAL = {None, "unknown", "unspecified", "N/A", "0:1"}


def require(condition, message):
    if not condition:
        raise ValueError(message)


def command(args):
    result = subprocess.run(args, stdout=subprocess.PIPE, stderr=subprocess.PIPE, check=False)
    if result.returncode:
        # Keep local paths out of reports, including paths echoed by FFmpeg.
        message = result.stderr.decode(errors="replace").strip().splitlines()
        for arg in args:
            value = str(arg)
            if value.startswith("/"):
                message = [line.replace(value, "<local file>") for line in message]
        raise RuntimeError(f"{Path(args[0]).name} ({result.returncode}): " + " / ".join(message[-4:]))
    return result.stdout


def probe(path, *args):
    return json.loads(command(["ffprobe", "-v", "error", *args, "-of", "json", str(path)]))


def optional_int(row, key):
    value = row.get(key)
    return int(value) if value not in (None, "N/A") else None


@dataclass
class Media:
    streams: list
    video: dict
    frames: list
    format: dict

    @property
    def ticks(self):
        return [int(frame["pts"]) for frame in self.frames]

    @property
    def base(self):
        return Fraction(self.video["time_base"])

    @property
    def pts(self):
        return [value*self.base for value in self.ticks]

    @property
    def durations(self):
        return [(d*self.base if (d:=optional_int(frame,"duration")) is not None else None)
                for frame in self.frames]

    @property
    def end(self):
        return self.pts[-1]+self.durations[-1] if self.durations[-1] is not None else None

    @property
    def size(self):
        return self.video["width"], self.video["height"]

    @property
    def rate_kind(self):
        pts = self.pts
        # A CFR grid may alternate integer steps after muxing into a coarse
        # clock. Bound the total phase error rather than classifying by metadata.
        rate = Fraction(self.video.get("r_frame_rate","0/1"))
        if rate and all(abs(t-pts[0]-i/rate)<=self.base for i,t in enumerate(pts)):
            return "cfr"
        return "vfr"


def inspect(path):
    meta = probe(path, "-show_streams", "-show_format")
    videos = [s for s in meta["streams"] if s["codec_type"]=="video"
              and not s.get("disposition",{}).get("attached_pic")]
    require(bool(videos), "No playable video stream")
    video = videos[0]
    frames = probe(path, "-select_streams", str(video["index"]), "-show_frames", "-show_entries",
                   "frame=pts,best_effort_timestamp,duration,width,height,pix_fmt,"
                   "sample_aspect_ratio,interlaced_frame,color_range,color_space,color_primaries,"
                   "color_transfer,chroma_location")["frames"]
    require(frames and all("pts" in f and f["pts"]==f.get("best_effort_timestamp") for f in frames),
            "Native video PTS are missing or ambiguous")
    media = Media(meta["streams"], video, frames, meta["format"])
    require(all(b>a for a,b in zip(media.ticks,media.ticks[1:])), "Non-monotonic video PTS")
    return media


def normalized(row,key):
    value = row.get(key)
    return None if value in NEUTRAL else value


def rendition(output, media):
    profile = output.suffix.lower()
    require(profile in {".nut",".mkv",".mp4",".mov"}, "Repair supports NUT, MKV, MP4 and MOV")
    require(all(s["codec_type"] in ("audio",) or s["index"]==media.video["index"]
                for s in media.streams), "Repair supports one video stream plus optional audio tracks")
    width,height = media.size
    require(media.video["pix_fmt"]=="yuv420p" and width%2==height%2==0,
            "Repair requires even dimensions and native 8-bit YUV 4:2:0")
    props = ("width","height","pix_fmt","sample_aspect_ratio",*COLOR)
    for frame in media.frames:
        require(not frame.get("interlaced_frame") and
                all(normalized(frame,key)==normalized(media.frames[0],key) for key in props),
                "Changing native picture properties or interlaced video")
    require(not media.video.get("side_data_list"), "Video side data requires a dedicated preservation path")
    require(media.video.get("color_transfer") not in ("smpte2084","arib-std-b67"),
            "HDR repair requires a dedicated color pipeline")
    durations = media.durations
    require(all(d is not None and d>0 for d in durations), "Source has unspecified native frame durations")
    supported = media.pts
    # MOV stores sample duration by decode order. Without reordered pictures
    # our encoder can preserve durations that follow the presentation steps.
    if profile in (".mp4",".mov"):
        require(all(d==b-a for d,a,b in zip(durations,supported,supported[1:])),
                "MOV/MP4 sample durations differ from adjacent PTS in presentation order")
        scale = media.base.denominator
        require(scale <= 2**31-1, "Video timebase exceeds the MOV/MP4 timescale limit")
        movie = math.lcm(scale,*(Fraction(s["time_base"]).denominator for s in media.streams))
        require(movie <= 2**31-1, "Common A/V edit-list timescale is not representable")
        result = ["-c:v","libx264","-qp","0","-preset","veryfast","-bf","0","-threads:v","4",
                  "-video_track_timescale",str(scale),"-movie_timescale",str(movie),"-use_editlist","1"]
    else:
        require(len(set(durations))==1, "NUT/MKV path requires one native packet duration")
        if profile==".mkv":
            require(all((p*1000).denominator==1 for p in (*supported,media.end)),
                    "MKV millisecond timebase cannot represent the original presentation schedule")
        result = ["-c:v","ffv1","-level","3","-slicecrc","0","-g","1","-threads:v","4"]
    for field, opt in COLOR.items():
        value = normalized(media.video,field) or normalized(media.frames[0],field)
        if value is not None:
            result.extend((opt,str(value)))
    return result


def audio_fingerprint(path):
    data = probe(path, "-select_streams", "a", "-show_streams", "-show_packets",
                 "-show_data_hash", "sha256", "-show_entries",
                 "stream=index,codec_name,profile,time_base,start_pts,duration_ts,sample_rate,channels,"
                 "channel_layout,extradata_hash:packet=stream_index,pts,dts,duration,flags,data_hash:"
                 "packet_side_data")
    grouped = {s["index"]:[] for s in data.get("streams",[])}
    audio = []
    for packet in data.get("packets",[]):
        grouped[packet["stream_index"]].append(packet)
    for audio_index,s in enumerate(data.get("streams",[])):
        base = Fraction(s["time_base"])
        rows = []
        for p in grouped[s["index"]]:
            times = tuple(str(Fraction(p[k])*base) if k in p else None
                          for k in ("pts","dts","duration"))
            rows.append((times,p.get("flags"),p["data_hash"],p.get("side_data_list",[])))
        decoded = command([*FFMPEG, "-v","error","-i",str(path),"-map",f"0:a:{audio_index}",
                           "-c:a","pcm_f64le","-f","hash","-hash","sha256","-"]).decode().strip()
        require(decoded.startswith("SHA256="), "Missing decoded audio fingerprint")
        properties = [s.get(k) for k in ("codec_name","profile","sample_rate","channels",
                                       "channel_layout","extradata_hash")]
        stream_times = [str(Fraction(s[k])*base) if k in s and s[k]!="N/A" else None
                        for k in ("start_pts","duration_ts")]
        audio.append((properties,stream_times,rows,decoded))
    return audio


def exact_expression(values, start=0):
    # Compress affine runs before building a balanced decision tree. PTS are
    # exact integers, passed through FFmpeg's double expression evaluator.
    runs = []
    i = 0
    while i < len(values):
        step = values[i+1]-values[i] if i+1<len(values) else 0
        j = i+1
        while j<len(values) and values[j]-values[j-1]==step:
            j += 1
        runs.append((i+start,values[i],step))
        i = j

    def tree(a,b):
        if b-a==1:
            offset, value, delta = runs[a]
            return f"({value}+{delta}*(N-{offset}))" if delta else str(value)
        middle = (a+b)//2
        return f"if(lt(N\\,{runs[middle][0]})\\,{tree(a,middle)}\\,{tree(middle,b)})"
    require(all(abs(t)<2**52 for t in values), "PTS exceed exact FFmpeg expression range")
    return tree(0,len(runs))


def encode_cmd(source, output, media, work):
    options = rendition(output,media)
    w,h = media.size
    nominal = 1/media.durations[-1]
    sar = normalized(media.video,"sample_aspect_ratio") or normalized(media.frames[0],"sample_aspect_ratio")
    graph = work/"native-pts.filter"
    filters = [f"settb={media.base}",f"setpts={exact_expression(media.ticks)}"]
    if sar:
        filters.append("setsar="+sar.replace(":","/")+":max=65535")
    graph.write_text(",".join(filters),encoding="ascii")
    cmd = [*FFMPEG,"-v","error","-copyts","-filter_threads","1","-f","rawvideo","-pix_fmt","yuv420p",
           "-video_size",f"{w}x{h}","-framerate",str(nominal),"-i","pipe:0","-i",str(source),
           "-map","0:v:0","-map","1:a?","-map_metadata","1","-map_chapters","1",
           "-filter_script:v",str(graph),"-fps_mode","passthrough","-enc_time_base",str(media.base),
           "-pix_fmt","yuv420p","-c:a","copy","-avoid_negative_ts","disabled",*options,
           str(output)]
    return cmd


def decode_cmd(source, media):
    return [*FFMPEG,"-v","info","-copyts","-noautorotate","-threads:v","4","-filter_threads","1",
            "-i",str(source),"-map",f"0:{media.video['index']}","-vf","showinfo=checksum=0",
            "-fps_mode","passthrough","-an","-sn","-dn","-c:v","rawvideo","-pix_fmt","yuv420p",
            "-threads:v","1","-f","rawvideo","pipe:1"]


def check_trace(log, media):
    log.seek(0)
    text = log.read().decode(errors="replace")
    matches = re.findall(r"config in time_base:\s*(\d+/\d+)",text)
    stamps = re.findall(r"\bn:\s*(\d+)\s+pts:\s*(-?\d+)\s+pts_time:",text)
    require(matches and len(set(matches))==1, "Missing or changing decoder clock")
    base = Fraction(matches[0])
    require([(int(i),int(t)*base) for i,t in stamps]==list(enumerate(media.pts)),
            "Frame transport did not follow native presentation order")


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream,"sha256").hexdigest()


def frame_hashes(path, video_index):
    result = command([*FFMPEG,"-v","error","-noautorotate","-threads:v","4","-i",str(path),
                      "-map",f"0:{video_index}","-an","-sn","-dn","-c:v","rawvideo",
                      "-threads:v","1","-pix_fmt","yuv420p","-fps_mode","passthrough",
                      "-f","framehash","-hash","sha256","-"]).decode()
    return [line.rsplit(",",1)[1].strip() for line in result.splitlines() if not line.startswith("#")]


def verify(source, output, before, submitted):
    after = inspect(output)
    require(after.pts==before.pts, "Output changes one or more exact rational presentation timestamps")
    require(after.durations==before.durations, "Output changes one or more native frame durations")
    require(after.end==before.end and after.rate_kind==before.rate_kind,
            "Output changes video end or CFR/VFR classification")
    for field in ("duration","start_time"):
        a,b = (x.format.get(field) for x in (before,after))
        require((Fraction(a) if a is not None else None)==(Fraction(b) if b is not None else None),
                "Output changes container "+field)
    for field in ("width","height","pix_fmt","sample_aspect_ratio",*COLOR):
        require(normalized(before.video,field)==normalized(after.video,field) and
                all(normalized(a,field)==normalized(b,field)
                    for a,b in zip(before.frames,after.frames,strict=True)),
                "Output changes video property "+field)
    require(frame_hashes(output,after.video["index"])==submitted,
            "Decoded lossless output differs from the submitted frames")
    require(audio_fingerprint(source)==audio_fingerprint(output),
            "Audio packets, exact timing, priming, or decoded samples changed")
    return dict(frames=len(submitted), time_base=str(after.base), rate_kind=after.rate_kind,
                video_start=str(after.pts[0]), video_end=str(after.end),
                container_duration=after.format.get("duration"),
                frame_pts_and_durations_exact=True, decoded_submission_exact=True,
                audio_packets_and_samples_exact=True)
