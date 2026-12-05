#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 NanoTank.
"""Export deterministic multi-audio fixtures through the actual Shotcut UI."""
import argparse
import array
from fractions import Fraction
import json
import math
import os
import shutil
from pathlib import Path

from workspace import ROOT, Workspace


FREQUENCIES = (440, 701, 1039, 1451, 1823)
RATE = 48000


def level(samples, frequency, start, end):
    low, high = int(start * RATE), int(end * RATE)
    segment = samples[low:high]
    phase = 2 * math.pi * frequency / RATE
    real = sum(sample * math.cos(phase * i) for i, sample in enumerate(segment))
    imag = sum(sample * math.sin(phase * i) for i, sample in enumerate(segment))
    return 2 * math.hypot(real, imag) / len(segment)


def acceptance(appdir, profile, fps, keep, hardware_encoder, export_to=None, desktop=False,
               screenshots=False):
    launch = appdir / "AppRun" if appdir else ROOT / "extensions/build/run-local.sh"
    probe = appdir / "usr/bin/ffprobe" if appdir else "ffprobe"
    ffmpeg = "ffmpeg"
    workspace = Workspace("multi-audio", profile, manual=keep)
    work = workspace.path

    def run(args, **options):
        return workspace.run(args, check=True, timeout=30, **options)

    run([ffmpeg, "-v", "error", "-f", "lavfi", "-i",
         f"testsrc2=size=64x36:rate={fps}:duration=2.25", "-f", "lavfi", "-i",
         f"sine=frequency={FREQUENCIES[0]}:sample_rate={RATE}:duration=2.25",
         "-c:v", "ffv1", "-threads", "1", "-c:a", "pcm_s16le", work / "source.mkv"])
    for i, frequency in enumerate(FREQUENCIES[1:], 1):
        args = [ffmpeg, "-v", "error", "-f", "lavfi", "-i",
                f"sine=frequency={frequency}:sample_rate={RATE}:duration=2.25"]
        run([*args, "-c:a", "pcm_s16le", work / f"tone-{i}.wav"])

    appdata = work / "appdata"
    appdata.mkdir()
    runtime = work / "runtime"
    runtime.mkdir(mode=0o700)
    (appdata / "shotcut.ini").write_text(
        f"language=en\n[player]\nprofile={profile}\noldVideoOutput=true\n"
    )
    env = dict(os.environ, QT_QPA_PLATFORM="xcb" if desktop else "offscreen",
               SDL_AUDIODRIVER="dummy", SHOTCUT_WATCHDOG="1",
               SHOTCUT_NANOTANK_APPDATA=str(appdata), NANOTANK_INTEGRATION_WORK=str(work),
               TMPDIR=str(work), XDG_RUNTIME_DIR=str(runtime),
               NANOTANK_INTEGRATION_SELFTEST="1", NANOTANK_MULTI_AUDIO_SELFTEST="1")
    if not desktop:
        env["QT_QUICK_BACKEND"] = "software"
    if screenshots:
        env["NANOTANK_MULTI_AUDIO_SCREENSHOTS"] = "1"
    if appdir:
        env["NANOTANK_MULTI_AUDIO_PACKAGE"] = "1"
    if hardware_encoder:
        env["NANOTANK_MULTI_AUDIO_HW_ENCODER"] = hardware_encoder
    with (work / "application.log").open("wb") as log:
        workspace.run([launch], env=env, stdout=log, stderr=log, check=True, timeout=260)
    assert (work / "passed").read_text() == "passed\n"

    cases = {
        "standard.mkv": [(None, None, 1, {0, 1, 2, 3})],
        "single.mkv": [("Deutsch", "deu", 1, {0, 1})],
        "two.mp4": [("Deutsch", "deu", 0, {0, 1}), ("English", "eng", 1, {0, 2})],
        "three.mov": [("Deutsch", "deu", 0, {0, 1}), ("English", "eng", 1, {0, 2}),
                      ("Music", "und", 0, {0, 3})],
        "five.mkv": [("Deutsch", "deu", 0, {0, 1}), ("English", "eng", 1, {0, 2}),
                     ("Music", "und", 0, {0, 3}), ("Original", "und", 0, {0}),
                     ("Music only", "fra", 0, {3})],
    }
    cases["assigned.mkv"] = [
        (name, language, default, sources | ({4} if i in (0, 3) else set()))
        for i, (name, language, default, sources) in enumerate(cases["five.mkv"])
    ]
    report = {}
    decoded = {}
    for file, expected in cases.items():
        data = json.loads(run([probe, "-v", "error", "-count_frames", "-show_streams",
                              "-show_format", "-show_chapters", "-of", "json", work / file],
                              capture_output=True).stdout)
        pictures = [stream for stream in data["streams"] if stream["codec_type"] == "video"]
        tracks = [stream for stream in data["streams"] if stream["codec_type"] == "audio"]
        assert len(pictures) == 1 and len(tracks) == len(expected), (file, data["streams"])
        partial = file == "two.mp4"
        frames = round(2 * fps)
        expected_frames = frames - 12 if partial else frames
        assert int(pictures[0]["nb_read_frames"]) == expected_frames, (file, pictures)
        expected_duration = float(expected_frames / fps)
        assert abs(float(data["format"]["duration"]) - expected_duration) < 0.045, (file, data)
        assert [chapter["tags"]["title"] for chapter in data["chapters"]] == ["Start", "Chapter"], file
        assert abs(float(data["chapters"][1]["start_time"]) - (18 - (9 if partial else 0)) / fps) < 0.002
        lengths = set()
        levels = []
        for i, (stream, (name, language, default, audible)) in enumerate(zip(tracks, expected)):
            tags = {key.lower(): value for key, value in stream.get("tags", {}).items()}
            if name:
                assert tags.get("title", tags.get("handler_name")) == name, (file, stream)
                actual_language = {"ger": "deu", "fre": "fra"}.get(tags.get("language"),
                                                                    tags.get("language", "und"))
                assert actual_language == language, (file, stream)
                assert stream["disposition"]["default"] == default, (file, stream)
            assert abs(float(stream.get("start_time", 0))) < 0.033, (file, stream)
            pcm = run([ffmpeg, "-v", "error", "-i", work / file, "-map", f"0:a:{i}",
                       "-ac", "1", "-ar", str(RATE), "-f", "f32le", "pipe:1"],
                      capture_output=True).stdout
            samples = array.array("f")
            samples.frombytes(pcm)
            lengths.add(len(samples))
            assert abs(len(samples) / RATE - expected_duration) < 0.025, (file, i, len(samples))
            values = [level(samples, hertz, 0.56, 0.72) for hertz in FREQUENCIES]
            levels.append(values)
            for source, value in enumerate(values):
                assert (value > .024 if source in audible else value < .0035), (file, i, values)
            if 1 in audible:
                assert .035 < values[1] < .055, (file, "track volume", values)
            if 0 in audible:
                assert .062 < values[0] < .078, (file, "video track and master gain", values)
            if 2 in audible:
                onset = .4 - (9 / float(fps) if partial else 0)
                if onset > .03:
                    assert level(samples, FREQUENCIES[2], .005, onset - .01) < .003, (file, "pre-onset")
                assert level(samples, FREQUENCIES[2], onset + .03, onset + .12) > .04, (file, "onset")
            decoded[file, i] = samples
        assert len(lengths) == 1, (file, lengths)
        report[file] = {"probe": data, "levels": levels, "samples_per_track": lengths.pop()}

    display = json.loads((work / "output-presentation.json").read_text())
    assert len(display) == 10, display
    for file in ("ten.mp4", "ten.mkv"):
        data = json.loads(run([probe, "-v", "error", "-select_streams", "a", "-show_streams",
                               "-show_packets", "-of", "json", work / file], capture_output=True).stdout)
        assert len(data["streams"]) == len(display), file
        comparison = []
        for i, (stream, row) in enumerate(zip(data["streams"], display)):
            tags = {key.lower(): value for key, value in stream.get("tags", {}).items()}
            name = tags.get("title", tags.get("handler_name"))
            language = {"ger": "deu", "fre": "fra"}.get(tags.get("language"),
                                                               tags.get("language", "und"))
            channels = 1 if i == 9 else 2
            target = 96_000 if i == 9 else 128_000
            assert name and row["name"].endswith(name), (file, i, name, row)
            assert stream["codec_name"] == "aac" and "AAC" in row["settings"], (file, i, row)
            assert language in row["settings"].split(" · "), (file, i, language, row)
            assert stream["channels"] == channels, (file, i, stream)
            assert ("Mono" if channels == 1 else "Stereo") in row["settings"], (file, i, row)
            assert bool(stream["disposition"]["default"]) == ("Default audio track" in row["settings"]), (file, i, row)
            assert f"{target // 1000}k" in row["settings"], (file, i, row)
            packets = [packet for packet in data["packets"] if packet["stream_index"] == stream["index"]]
            duration = sum(float(packet.get("duration_time", 0)) for packet in packets)
            measured = sum(int(packet["size"]) * 8 for packet in packets) / duration
            # AAC uses a target bitrate. This short synthetic fixture does not
            # have a guaranteed exact average after encoding and muxing.
            assert .55 * target < measured < 1.4 * target, (file, i, measured, target)
            comparison.append({"display": row, "codec": stream["codec_name"], "channels": channels,
                               "language": language, "target_bps": target, "measured_bps": measured})
        report[file] = comparison

    # All lossless full-timeline exports use the same video and original tone.
    assert decoded["single.mkv", 0] == decoded["five.mkv", 0]
    video_hashes = []
    for file in ("standard.mkv", "single.mkv", "five.mkv"):
        video_hashes.append(run([ffmpeg, "-v", "error", "-i", work / file, "-map", "0:v:0",
                                 "-f", "hash", "-"], capture_output=True).stdout)
    assert len(set(video_hashes)) == 1, video_hashes

    # Without a custom WAV, Camera Flash adds no sound to the original tone.
    original = decoded["five.mkv", 3]
    music = decoded["five.mkv", 2]
    music_only = decoded["five.mkv", 4]
    residual = [a - b - c for a, b, c in zip(music, music_only, original)]
    assert max(map(abs, residual)) < .005, "unexpected default shutter audio"

    if (work / "denoised.mkv").exists():
        noise = []
        for file in ("denoised.mkv", "dry.mkv"):
            pcm = run([ffmpeg, "-v", "error", "-i", work / file, "-map", "0:a:5",
                       "-ac", "1", "-ar", str(RATE), "-f", "f32le", "pipe:1"],
                      capture_output=True).stdout
            signal = array.array("f")
            signal.frombytes(pcm)
            noise.append(level(signal, FREQUENCIES[4], .55, .85))
        assert noise[1] > .06 and noise[0] < noise[1] / 2, noise
        report["RNNoise"] = {"wet": noise[0], "dry": noise[1]}
    if appdir:
        assert "RNNoise" in report
        speed = json.loads(run([probe, "-v", "error", "-show_streams", "-of", "json",
                                work / "speed.mkv"], capture_output=True).stdout)
        assert len([item for item in speed["streams"] if item["codec_type"] == "audio"]) == 6
        report["Speed Ramp"] = speed

    if hardware_encoder:
        hardware = json.loads(run([probe, "-v", "error", "-show_streams", "-of", "json",
                                   work / "hardware.mp4"], capture_output=True).stdout)
        assert len([item for item in hardware["streams"] if item["codec_type"] == "video"]) == 1
        assert len([item for item in hardware["streams"] if item["codec_type"] == "audio"]) >= 5
        report["Hardware encoder"] = {"encoder": hardware_encoder, "probe": hardware}
    assert not list(work.glob(".shotcut-audio-*")), "artifact leak after success or cancellation"
    (work / "multi-audio-report.json").write_text(json.dumps(report, indent=2, ensure_ascii=False))
    if export_to:
        for file in ("two.mp4", "three.mov"):
            shutil.copy2(work / file, export_to / file)
    workspace.success()
    print(workspace.path if keep else workspace.report_path)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--appdir", type=Path)
    parser.add_argument("--keep-for-review", action="store_true")
    parser.add_argument("--desktop", action="store_true")
    parser.add_argument("--screenshots", action="store_true", help="Capture the rendered audio UI for review")
    parser.add_argument("--hardware-encoder", help="Test an available MLT encoder (e.g. h264_nvenc)")
    args = parser.parse_args()
    if args.screenshots and not args.keep_for_review:
        parser.error("--screenshots requires --keep-for-review")
    for profile, fps in (("atsc_1080p_25", Fraction(25)), ("atsc_1080p_2997", Fraction(30000, 1001))):
        acceptance(args.appdir.resolve() if args.appdir else None, profile, fps,
                   args.keep_for_review, args.hardware_encoder, desktop=args.desktop,
                   screenshots=args.screenshots)


if __name__ == "__main__":
    main()
