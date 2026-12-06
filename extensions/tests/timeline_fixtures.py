#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank.
# SPDX-License-Identifier: GPL-3.0-or-later
"""Reproducible Phase 1 projects for local Shotcut Timeline diagnostics."""

import argparse
from dataclasses import asdict, dataclass, replace
from fractions import Fraction
import hashlib
import json
from pathlib import Path
import subprocess
import xml.etree.ElementTree as ET

from timeline_diagnostics import edit_filters, mix_clip, properties
from workspace import Workspace


@dataclass(frozen=True)
class Case:
    name: str
    clips: int = 100
    resolution: int = 1080
    fps: str = "25/1"
    video_tracks: int = 1
    audio_tracks: int = 2
    filters: bool = False
    transitions: bool = False
    proxy: bool = False
    zoom: float = 4.0
    thumbnails: bool = True
    waveforms: bool = True
    sources_per_type: int = 1
    media_seconds: int = 12


REFERENCE = Case("c100")
MATRIX = {
    case.name: case for case in (
        *(replace(REFERENCE, name=f"c{count}", clips=count) for count in (10, 50, 100, 250, 500)),
        replace(REFERENCE, name="uhd", resolution=2160),
        replace(REFERENCE, name="uhd-ntsc", resolution=2160, fps="30000/1001"),
        replace(REFERENCE, name="uhd-wide", resolution=2160, video_tracks=3, audio_tracks=3),
        replace(REFERENCE, name="filters", filters=True),
        replace(REFERENCE, name="transitions", transitions=True),
        replace(REFERENCE, name="uhd-proxy", resolution=2160, proxy=True),
        replace(REFERENCE, name="uhd-no-thumbs", resolution=2160, thumbnails=False),
        replace(REFERENCE, name="uhd-no-waves", resolution=2160, waveforms=False),
        replace(REFERENCE, name="uhd-no-previews", resolution=2160, thumbnails=False, waveforms=False),
        replace(REFERENCE, name="c500-wide-zoom", clips=500, zoom=1.0),
        replace(REFERENCE, name="uhd-c500", clips=500, resolution=2160),
        replace(REFERENCE, name="mixed-edit", clips=300, video_tracks=3, audio_tracks=3,
                filters=True, transitions=True, sources_per_type=3, media_seconds=60),
    )
}

DIMENSIONS = {540: (960, 540), 1080: (1920, 1080), 2160: (3840, 2160)}


def media_name(height, fps):
    return f"moving-{height}-{fps.replace('/', '_')}.mp4"


def video_source(height, fps, seconds, source):
    base = media_name(height, fps)
    if seconds == 12 and source == 0:
        return base
    return f"{Path(base).stem}-{seconds}s-{source}.mp4"


def audio_source(seconds, source):
    return "tone.wav" if seconds == 12 and source == 0 else f"tone-{seconds}s-{source}.wav"


def media_bank(workspace, cases):
    """Encode once per source profile, independent of cuts and track counts."""
    directory = workspace.path / "media"
    directory.mkdir()
    profiles = {(case.resolution, case.fps, case.media_seconds, source)
                for case in cases for source in range(case.sources_per_type)}
    profiles.update((540, case.fps, case.media_seconds, source)
                    for case in cases if case.proxy for source in range(case.sources_per_type))
    audio_profiles = {(case.media_seconds, source)
                      for case in cases for source in range(case.sources_per_type)}
    video_by_name = {video_source(*profile): profile for profile in profiles}
    audio_by_name = {audio_source(*profile): profile for profile in audio_profiles}
    ffmpeg = ["nice", "-n", "10", "ffmpeg", "-nostdin", "-v", "error", "-filter_threads", "2"]
    with (workspace.path / "media.log").open("wb") as log:
        for name, (seconds, source) in sorted(audio_by_name.items()):
            workspace.run([*ffmpeg, "-f", "lavfi", "-i",
                           f"sine=frequency={659 + source * 73}:sample_rate=48000",
                           "-t", str(seconds), "-c:a", "pcm_s16le", str(directory / name)],
                          stdout=log, stderr=subprocess.STDOUT, timeout=60, check=True)
        for name, (height, fps, seconds, source) in sorted(video_by_name.items()):
            width, _ = DIMENSIONS[height]
            frames = round(seconds * Fraction(fps))
            pattern = f"testsrc2=size=480x270:rate={fps}"
            if source:
                pattern += f",hue=h={source * 47}"
            workspace.run([*ffmpeg, "-f", "lavfi", "-i", f"{pattern},scale={width}:{height}:flags=bilinear",
                           "-frames:v", str(frames), "-an", "-c:v", "libx264", "-threads", "4",
                           "-preset", "veryfast", "-g", str(round(Fraction(fps))), "-bf", "2",
                           "-pix_fmt", "yuv420p", "-color_range", "tv", "-colorspace", "bt709",
                           "-color_primaries", "bt709", "-color_trc", "bt709", "-movflags", "+faststart",
                           str(directory / name)],
                          stdout=log, stderr=subprocess.STDOUT, timeout=180, check=True)
    metadata = {}
    for path in sorted(directory.iterdir()):
        raw = workspace.run(["ffprobe", "-v", "error", "-show_entries",
                             "stream=codec_name,codec_type,width,height,avg_frame_rate,nb_frames,duration,sample_rate",
                             "-of", "json", str(path)], capture_output=True, timeout=15, check=True)
        streams = json.loads(raw.stdout)["streams"]
        if len(streams) != 1:
            raise ValueError(f"{path.name} must contain exactly one stream")
        stream = streams[0]
        if path.name in audio_by_name:
            if (stream["codec_name"], stream["sample_rate"], float(stream["duration"])) != (
                    "pcm_s16le", "48000", audio_by_name[path.name][0]):
                raise ValueError("unexpected WAV profile")
        else:
            height, fps, seconds, _ = video_by_name[path.name]
            if (stream["codec_name"], stream["width"], stream["height"], stream["avg_frame_rate"],
                    int(stream["nb_frames"])) != ("h264", *DIMENSIONS[height], fps,
                                                   round(seconds * Fraction(fps))):
                raise ValueError(f"unexpected video profile for {path.name}")
        with path.open("rb") as source:
            digest = hashlib.file_digest(source, "sha256").hexdigest()
        metadata[path.name] = {"stream": stream, "sha256": digest}
    return metadata


def write_project(case, path, media_relative="media"):
    width, height = DIMENSIONS[case.resolution]
    rate = Fraction(case.fps)
    source_length = round(case.media_seconds * rate)
    duration = int(rate) * (3 if case.sources_per_type > 1 else 1)
    slot = 2 * duration + round(2.12 * rate) - 2 * int(rate)
    tracks = case.audio_tracks + case.video_tracks
    length = ((case.clips + tracks - 1) // tracks) * slot
    root = ET.Element("mlt", {"LC_NUMERIC": "C", "title": "Shotcut", "producer": "main_bin"})
    ET.SubElement(root, "profile", description=f"{height}p {case.fps}", width=str(width),
                  height=str(height), progressive="1", sample_aspect_num="1",
                  sample_aspect_den="1", display_aspect_num="16", display_aspect_den="9",
                  frame_rate_num=str(rate.numerator), frame_rate_den=str(rate.denominator),
                  colorspace="709")
    properties(ET.SubElement(root, "playlist", id="main_bin"), xml_retain=1,
               shotcut__colorTransfer="sdr")
    properties(ET.SubElement(root, "producer", id="black", out=str(length - 1)),
               resource="0", mlt_service="color", length=length, eof="pause")
    background = ET.SubElement(root, "playlist", id="background")
    ET.SubElement(background, "entry", producer="black", out=str(length - 1))
    offsets = [(i * 43) % (source_length - duration) for i in range(case.clips)]
    for i in range(case.clips):
        audio = i % tracks < case.audio_tracks
        source = (i // tracks + i % tracks) % case.sources_per_type
        name = audio_source(case.media_seconds, source) if audio else video_source(
            case.resolution, case.fps, case.media_seconds, source)
        resource = f"{media_relative}/{name}"
        chain = ET.SubElement(root, "chain", id=f"chain_clip{i}", out=str(source_length - 1))
        properties(chain, resource=resource, mlt_service="avformat", length=source_length,
                   eof="pause", audio_index=0 if audio else -1, video_index=-1 if audio else 0)
        if case.filters:
            edit_filters(chain, i, audio)
        if case.proxy and not audio:
            chain.find("property[@name='resource']").text = (
                f"{media_relative}/{video_source(540, case.fps, case.media_seconds, source)}")
            properties(chain, shotcut__proxy=1, shotcut__resource=resource)

    mixes = {}
    if case.transitions:
        for track in range(case.audio_tracks, tracks):
            mixes[track] = mix_clip(root, track, track, track + tracks,
                                     offsets[track] + duration - 12, offsets[track + tracks])

    for track in range(tracks):
        audio = track < case.audio_tracks
        playlist = ET.SubElement(root, "playlist", id=f"track{track}")
        ordinal = track + 1 if audio else track - case.audio_tracks + 1
        properties(playlist, shotcut__name=f"{'A' if audio else 'V'}{ordinal}",
                   **{"shotcut__audio" if audio else "shotcut__video": 1})
        for i in range(track, case.clips, tracks):
            start = offsets[i]
            end = start + duration - 1
            gap = slot - duration
            if track in mixes and i == track:
                ET.SubElement(playlist, "entry", producer=f"chain_clip{i}",
                              **{"in": str(start), "out": str(end - 12)})
                ET.SubElement(playlist, "entry", producer=mixes[track], out="11")
                continue
            if track in mixes and i == track + tracks:
                start += 12
                gap = 2 * gap + 12
            ET.SubElement(playlist, "entry", producer=f"chain_clip{i}",
                          **{"in": str(start), "out": str(end)})
            ET.SubElement(playlist, "blank", length=str(gap))

    tractor = ET.SubElement(root, "tractor", id="tractor", shotcut="1", out=str(length - 1))
    properties(tractor, shotcut__timeline=1, shotcut__projectAudioChannels=2,
               shotcut__scaleFactor=case.zoom)
    ET.SubElement(tractor, "track", producer="background")
    for track in range(tracks):
        audio = track < case.audio_tracks
        ET.SubElement(tractor, "track", producer=f"track{track}", **({"hide": "video"} if audio else {}))
        properties(ET.SubElement(tractor, "transition", out=str(length - 1)),
                   mlt_service="mix", a_track=0, b_track=track + 1, always_active=1, sum=1)
        if not audio and track > case.audio_tracks:
            properties(ET.SubElement(tractor, "transition", out=str(length - 1)),
                       mlt_service="qtblend", a_track=0, b_track=track + 1)
    ET.indent(root)
    ET.ElementTree(root).write(path, encoding="utf-8", xml_declaration=True)


def validate_project(case, path):
    root = ET.parse(path).getroot()
    tracks = [
        track for track in root.findall("playlist") if track.get("id").startswith("track")
    ]
    chains = {chain.get("id"): chain for chain in root.findall("chain")}
    if len(tracks) != case.audio_tracks + case.video_tracks or len(chains) != case.clips:
        raise ValueError(f"{case.name}: unexpected track or clip count")
    entries = [entry for track in tracks for entry in track.findall("entry")]
    regular = [entry for entry in entries if entry.get("producer") in chains]
    if len({entry.get("producer") for entry in regular}) != case.clips or len(regular) != case.clips:
        raise ValueError(f"{case.name}: expected one cut per parent")
    if len(entries) - len(regular) != (case.video_tracks if case.transitions else 0):
        raise ValueError(f"{case.name}: unexpected transition count")
    for entry in regular:
        chain = chains[entry.get("producer")]
        if not (0 <= int(entry.get("in")) <= int(entry.get("out")) <= int(chain.get("out"))):
            raise ValueError(f"{case.name}: source range outside media")
        for prop in chain.findall("property"):
            if prop.get("name") in {"resource", "shotcut:resource"} and not (path.parent / prop.text).is_file():
                raise ValueError(f"{case.name}: missing synthetic resource {Path(prop.text).name}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cases", nargs="+", choices=MATRIX, default=list(MATRIX))
    parser.add_argument("--keep-for-review", action="store_true",
                        help="retain the generated projects and media for manual inspection")
    args = parser.parse_args()
    cases = [MATRIX[name] for name in dict.fromkeys(args.cases)]
    workspace = Workspace("timeline", "phase1-fixtures", manual=args.keep_for_review,
                          report_files=("fixtures.json", "media.log"))
    try:
        manifest = {"schema": 1, "media": media_bank(workspace, cases), "cases": []}
        for case in cases:
            path = workspace.path / f"{case.name}.mlt"
            write_project(case, path)
            validate_project(case, path)
            with path.open("rb") as project:
                digest = hashlib.file_digest(project, "sha256").hexdigest()
            manifest["cases"].append({**asdict(case), "project_sha256": digest})
        (workspace.path / "fixtures.json").write_text(json.dumps(manifest, indent=2) + "\n")
        workspace.success()
        print(f"{len(cases)} fixtures validated, run {workspace.data['id']}")
        print(workspace.path if args.keep_for_review else workspace.report_path)
    finally:
        workspace.finish()


if __name__ == "__main__":
    main()
