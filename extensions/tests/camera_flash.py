#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 NanoTank.
"""Render the native Camera Flash on a multitrack MLT output."""
import argparse
from array import array
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import wave
from time import monotonic
from xml.etree import ElementTree as ET

from workspace import Workspace

ROOT = Path(__file__).resolve().parents[2]


def properties(node, **values):
    for name, value in values.items():
        ET.SubElement(node, "property", name=name).text = str(value)
    return node


def project(path, rate, flashes, *, size=(160, 90), length=90, layered=False, media=None, audio_file=None, still=None):
    width, height = size
    root = ET.Element("mlt", producer="timeline")
    ET.SubElement(root, "profile", width=str(width), height=str(height),
                  frame_rate_num=str(rate[0]), frame_rate_den=str(rate[1]), progressive="1",
                  sample_aspect_num="1", sample_aspect_den="1",
                  display_aspect_num="16", display_aspect_den="9", colorspace="709")
    for identifier, color in [("red", "#603020"), ("blue", "#303060"), ("top", "#485b70")]:
        producer = properties(ET.SubElement(root, "producer", id=identifier),
                              mlt_service="color", resource=color)
        if identifier == "top" and layered:
            properties(ET.SubElement(producer, "filter"), mlt_service="brightness", level=".65")
    if media:
        properties(ET.SubElement(root, "chain", id="motion"), mlt_service="avformat", resource=media)
    if audio_file:
        properties(ET.SubElement(root, "chain", id="sound"), mlt_service="avformat",
                   resource=audio_file)
        audio_track = ET.SubElement(root, "playlist", id="audio")
        ET.SubElement(audio_track, "entry", producer="sound",
                      **{"in": "0", "out": str(length - 1)})
    if still:
        properties(ET.SubElement(root, "producer", id="still"), mlt_service="qimage",
                   resource=still, length=length)
    playlist = ET.SubElement(root, "playlist", id="video")
    if still:
        ET.SubElement(playlist, "entry", producer="still", **{"in": "0", "out": str(length - 1)})
    elif media:
        for producer, start, end in [("motion", 0, 9), ("red", 0, 59), ("motion", 10, 29)]:
            ET.SubElement(playlist, "entry", producer=producer, **{"in": str(start), "out": str(end)})
    else:
        cut = min(10, length // 2)
        for producer, count in [("red", cut), ("blue", length - cut)]:
            ET.SubElement(playlist, "entry", producer=producer, **{"in": "0", "out": str(count - 1)})
    if layered:
        overlay = ET.SubElement(root, "playlist", id="overlay")
        ET.SubElement(overlay, "blank", length="4")
        ET.SubElement(overlay, "entry", producer="top", **{"in": "0", "out": "10"})
    tractor = ET.SubElement(root, "tractor", id="timeline", **{"in": "0", "out": str(length - 1)})
    ET.SubElement(tractor, "track", producer="video")
    if layered:
        ET.SubElement(tractor, "track", producer="overlay")
        properties(ET.SubElement(tractor, "transition"), mlt_service="qtblend", a_track=0,
                   b_track=1, rect=f"0 0 {width // 2} {height} 1")
    if audio_file:
        ET.SubElement(tractor, "track", producer="audio", hide="video")
        properties(ET.SubElement(tractor, "transition"), mlt_service="mix", a_track=0,
                   b_track=2 if layered else 1, always_active=1, sum=1)
    for flash in flashes:
        properties(ET.SubElement(tractor, "filter"), mlt_service="nanotank_camera_flash", **flash)
    ET.ElementTree(root).write(path, encoding="utf-8", xml_declaration=True)


def pcm(data):
    samples = array("i")
    samples.frombytes(data)
    if sys.byteorder != "little":
        samples.byteswap()
    return samples


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--appdir", type=Path)
    parser.add_argument("--appimage", type=Path)
    parser.add_argument("--bloom-gallery", type=Path, help="copy the five comparison images to this directory")
    parser.add_argument("--application", action="store_true", help="also exercise the Shotcut dialogs")
    parser.add_argument("--repository", type=Path, default=ROOT / "build/local/extensions/repository")
    args = parser.parse_args()
    workspace = Workspace("camera-flash", "render")
    work = workspace.path
    env = dict(os.environ, QT_QPA_PLATFORM="offscreen", MLT_REPOSITORY=str(args.repository.resolve()))
    appdir = args.appdir
    if args.appimage:
        workspace.run([args.appimage.resolve(), "--appimage-extract"], cwd=work,
                      stdout=subprocess.DEVNULL, check=True, timeout=90)
        appdir = work / "squashfs-root"
    if appdir:
        bundle = appdir.resolve() / "usr/bin"
        melt = bundle / "bin/melt-7"
        env.update(LD_LIBRARY_PATH=str(bundle / "lib"), MLT_REPOSITORY=str(bundle / "lib/mlt-7"),
                   MLT_DATA=str(bundle / "share/mlt-7"), MLT_PROFILES_PATH=str(bundle / "share/mlt-7/profiles"),
                   QT_PLUGIN_PATH=str(bundle / "lib/qt6"))
    else:
        melt = shutil.which("melt")
    report = {}

    def render(name, rate, flashes, **kwargs):
        xml = work / f"{name}.mlt"
        movie = work / f"{name}.mkv"
        project(xml, rate, flashes, **kwargs)
        start = monotonic()
        with (work / f"{name}.log").open("wb") as log:
            workspace.run([melt, xml, "-consumer", f"avformat:{movie}", "vcodec=ffv1",
                           "threads=2", "acodec=pcm_s24le", "ar=48000", "real_time=-1",
                           "terminate_on_pause=1"], env=env, stdout=log, stderr=log,
                          check=True, timeout=180)
        return movie, round(monotonic() - start, 3)

    def decode(movie, *options):
        return workspace.run(["ffmpeg", "-v", "error", "-i", movie, *options, "-"],
                             capture_output=True, check=True, timeout=90).stdout

    def video(movie):
        samples = decode(movie, "-an", "-vf", "format=rgb24", "-f", "rawvideo", "-threads", "1")
        stride = 160 * 90 * 3
        return [samples[i:i + stride] for i in range(0, len(samples), stride)]

    def audio(movie):
        return pcm(decode(movie, "-vn", "-f", "s32le"))

    def white(peak, duration, symmetric=1, **kwargs):
        return dict(peak=peak, duration=duration, symmetric=symmetric, white=1, intensity=100,
                    **kwargs)

    rate = (25, 1)
    clean, _ = render("clean", rate, [])
    clean_frames = video(clean)
    flashes = [
        white(10 + 8 * i, 3 + i % 5, int(i < 5), shutter=0)
        for i in range(10)
    ]
    movie, _ = render("curves", rate, flashes)
    frames = video(movie)
    expected = set()
    for flash in flashes:
        peak, duration = flash["peak"], flash["duration"]
        before = duration // 2 if flash["symmetric"] else 1
        expected.update(range(peak - before, peak - before + duration))
        assert set(frames[peak]) == {255}, (peak, set(frames[peak]))
    assert len(frames) == len(clean_frames) == 90
    assert {i for i in range(90) if frames[i] != clean_frames[i]} == expected
    assert not any(audio(movie))
    report["curve_cases"] = len(flashes)

    workspace.run(["ffmpeg", "-v", "error", "-f", "lavfi", "-i",
                   "testsrc2=size=160x90:rate=25", "-frames:v", "30", "-c:v", "ffv1",
                   work / "motion.mkv"], check=True, timeout=30)
    scene = {"layered": True, "media": work / "motion.mkv"}
    baseline, _ = render("layered-baseline", rate, [], **scene)
    flashes = [dict(peak=7, shutter=0), white(10, 5, shutter=0), dict(peak=73, shutter=0)]
    changed, _ = render("layered-flashes", rate, flashes, **scene)
    before, after = video(baseline), video(changed)
    assert set(after[10]) == {255}
    assert after[7] != before[7] and len(set(after[7])) > 12
    assert after[73] != before[73] and len(set(after[73])) > 10
    assert before[40] == after[40] == after[41] and before[80] == after[80]
    assert before[80] != before[81]
    report["layered_motion_hold_resume"] = True

    sound = work / "custom shutter.wav"
    # Unique peak with a lead-in. The render should put this peak on the flash frame.
    frames, impulse = 6144, 2880
    waveform = [max(0, 12000 - 9 * abs(i - impulse)) for i in range(frames)]
    waveform[impulse] = 30000
    stereo = array("h", (value for sample in waveform for value in (sample, -sample)))
    expected_samples = [value << 16 for value in stereo]
    if sys.byteorder != "little":
        stereo.byteswap()
    with wave.open(str(sound), "wb") as wav:
        wav.setparams((2, 2, 48000, frames, "NONE", "not compressed"))
        wav.writeframes(stereo.tobytes())

    silent, _ = render("silent-default", rate, [white(14, 3)], length=30)
    legacy, _ = render("legacy-default", rate, [white(14, 3, shutter=1)], length=30)
    missing, _ = render("missing-custom", rate,
                        [white(14, 3, shutter=1, **{"av.filename": work / "missing.wav"})], length=30)
    assert not any(audio(silent)) and not any(audio(legacy)) and not any(audio(missing))
    assert video(silent) == video(legacy) == video(missing)
    assert set(video(silent)[14]) == {255}
    report["silent_default_legacy_and_missing"] = True
    rates = [(24000, 1001), (24, 1), rate, (30000, 1001), (30, 1), (50, 1),
             (60000, 1001), (60, 1)]
    sync_report = {}
    for num, den in rates:
        movie, _ = render(f"sync-{num}-{den}", (num, den),
                          [white(14, 3, shutter=1, offset=-2, gain=0, **{"av.filename": sound})], length=30)
        samples = audio(movie)
        # Align the entire waveform by least squared error around the expected
        # fractional sample timing. The encoded PCM is measured after decoding.
        start = (12 * 48000 * den / num) - 2880
        expected_start = round(start)
        errors = []
        for delta in range(-4, 5):
            base = (expected_start + delta) * 2
            error = sum((samples[base + i] - s) ** 2 for i, s in enumerate(expected_samples))
            errors.append((error / sum(s * s for s in expected_samples), delta))
        error, delta = min(errors)
        assert abs(delta) <= 1 and error < .25, (num, den, errors)
        assert not any(samples[:(expected_start - 2) * 2])
        assert not any(samples[(expected_start + 6146) * 2:])
        sync_report[f"{num}/{den}"] = {"sample_delta": delta, "relative_squared_error": error}
    report["audio_sync"] = sync_report

    music = work / "loud.wav"
    workspace.run(["ffmpeg", "-v", "error", "-f", "lavfi", "-i",
                   "aevalsrc=0.98*sin(2*PI*440*t)|0.98*sin(2*PI*880*t):s=48000:d=1.2",
                   "-c:a", "pcm_s24le", music], check=True, timeout=30)
    clean, _ = render("headroom-clean", rate, [], length=30, audio_file=music)
    overlap = [white(14, 3, shutter=1, gain=6, **{"av.filename": sound}), white(15, 3, shutter=1, gain=6, **{"av.filename": sound})]
    with_flash, _ = render("headroom-overlap", rate, overlap, length=30, audio_file=music)
    original, combined = audio(clean), audio(with_flash)
    assert len(original) == len(combined) == 30 * 1920 * 2
    assert max(abs(sample) for sample in original) > int(.97 * (1 << 31))
    assert original[:12 * 1920 * 2] == combined[:12 * 1920 * 2]
    assert original[17 * 1920 * 2:] == combined[17 * 1920 * 2:]
    assert original != combined
    # The positive rail remains positive when the addition exhausts headroom.
    near_rail = [i for i, value in enumerate(combined) if value >= (1 << 31) - (1 << 17)]
    assert near_rail and any(original[i] > (1 << 30) for i in near_rail)
    report["overlapping_shutters_with_loud_original"] = True

    edges, _ = render("edges", rate, [white(0, 7), white(29, 7)], length=30)
    assert len(video(edges)) == 30 and set(video(edges)[-1]) == {255}
    assert len(audio(edges)) == 30 * 1920 * 2
    report["project_edges"] = True

    source = work / "highlight-fixture.png"
    # Dark room, luminous window, and three smaller practical highlights.
    workspace.run(["ffmpeg", "-v", "error", "-f", "lavfi", "-i", "color=0x182129:s=3840x2160",
                   "-vf", "drawbox=x=iw*.12:y=ih*.22:w=iw*.55:h=ih*.61:c=0x29323c:t=fill,"
                   "drawbox=x=iw*.45:y=ih*.35:w=iw*.10:h=ih*.20:c=0xfff7dd:t=fill,"
                   "drawbox=x=iw*.27:y=ih*.38:w=iw*.04:h=ih*.06:c=0xdddedc:t=fill,"
                   "drawbox=x=iw*.73:y=ih*.48:w=iw*.008:h=ih*.012:c=white:t=fill,"
                   "drawbox=x=iw*.78:y=ih*.54:w=iw*.012:h=ih*.018:c=0xffaf50:t=fill",
                   "-frames:v", "1", "-threads", "1", source], check=True, timeout=30)
    levels = [0, 25, 50, 75, 100]
    samples = []
    for amount in levels:
        movie, _ = render(f"bloom-{amount:03d}", rate,
                          [dict(peak=1, shutter=0, intensity=100, bloom=1, bloom_amount=amount)],
                          size=(1920, 1080), length=3, still=source)
        frame = work / f"bloom-{amount:03d}.png"
        workspace.run(["ffmpeg", "-v", "error", "-i", movie, "-vf", "select=eq(n\\,1)",
                       "-frames:v", "1", "-threads", "1", frame], check=True, timeout=30)
        rgb = decode(frame, "-vf", "format=rgb24", "-f", "rawvideo", "-threads", "1")

        def pixel(x, y):
            i = (round(y * 1080) * 1920 + round(x * 1920)) * 3
            return list(rgb[i:i + 3])

        samples.append([pixel(.5, .45), pixel(.56, .45), pixel(.65, .45)])
    highlights, halos, distant = map(list, zip(*samples))
    assert all(value == [255, 255, 255] for value in highlights), samples
    assert all(sum(b) - sum(a) >= 8 for a, b in zip(halos, halos[1:])), samples
    assert all(value == distant[0] for value in distant), samples
    report["bloom_peak_rgb"] = {"levels_pct": levels, "core": highlights, "halo": halos,
                                "far_from_highlight": distant}

    for size in [(1920, 1080), (3840, 2160)]:
        name = f"{size[1]}p"
        timings = {}
        for amount in [0, 100]:
            flashes = [dict(peak=frame, shutter=0, intensity=100, bloom_amount=amount)
                       for frame in range(1, 24, 3)]
            _, elapsed = render(f"{name}-benchmark-{amount}", rate, flashes,
                                size=size, length=24, still=source)
            timings[f"bloom_{amount}_wall_s"] = elapsed
        report[name] = timings

    if args.application or args.appimage:
        workspace.run(["ffmpeg", "-v", "error", "-f", "lavfi", "-i",
                       "nullsrc=s=64x36:r=25,geq=lum='32+2*N':cb=128:cr=128",
                       "-frames:v", "80", "-threads", "1", "-c:v", "ffv1",
                       work / "anchor-source.mkv"], check=True, timeout=30)
        data = work / "appdata"
        data.mkdir()
        (data / "shotcut.ini").write_text(
            "language=de\n[player]\nprofile=atsc_1080p_25\noldVideoOutput=true\n"
        )
        ui_env = dict(os.environ, QT_QPA_PLATFORM="offscreen", QT_QUICK_BACKEND="software",
                      SDL_AUDIODRIVER="dummy", SHOTCUT_WATCHDOG="1",
                      SHOTCUT_NANOTANK_APPDATA=str(data), NANOTANK_INTEGRATION_WORK=str(work),
                      NANOTANK_INTEGRATION_SELFTEST="1", NANOTANK_CAMERA_FLASH_SELFTEST="1")
        launcher = appdir.resolve() / "AppRun" if appdir else ROOT / "extensions/build/run-local.sh"
        with (work / "application.log").open("wb") as log:
            workspace.run([launcher], env=ui_env, stdout=log, stderr=log,
                          check=True, timeout=90)
        assert (work / "camera-flash.mlt.passed").read_text() == "passed\n"
        saved = work / "camera-flash-roundtrip.mlt"
        contents = saved.read_text()
        assert "nanotank_camera_flash" in contents and sound.name in contents
        movie = work / "saved-export.mkv"
        with (work / "saved-export.log").open("wb") as log:
            workspace.run([melt, saved, "-consumer", f"avformat:{movie}", "vcodec=ffv1",
                           "threads=2", "acodec=pcm_s24le", "ar=48000", "real_time=-1"],
                          env=env, stdout=log, stderr=log, check=True, timeout=90)
        rgb = decode(movie, "-an", "-vf", "crop=2:2,format=rgb24", "-f", "rawvideo",
                     "-threads", "1")
        assert len(rgb) == 50 * 12 and set(rgb[25 * 12:26 * 12]) == {255}
        samples = audio(movie)
        assert any(samples[24 * 1920 * 2:27 * 1920 * 2])
        assert not any(samples[:20 * 1920 * 2])
        moved = work / "camera-flash-moved.mlt"
        shifted = work / "moved-export.mkv"
        with (work / "moved-export.log").open("wb") as log:
            workspace.run([melt, moved, "-consumer", f"avformat:{shifted}", "vcodec=ffv1",
                           "threads=2", "acodec=pcm_s24le", "ar=48000", "real_time=-1"],
                          env=env, stdout=log, stderr=log, check=True, timeout=90)
        moved_samples = audio(shifted)
        delay = 3 * 1920 * 2
        assert not any(moved_samples[:delay]) and moved_samples[delay:] == samples[:-delay]
        preview_halos = json.loads((work / "preview-bloom.json").read_text())
        assert len(preview_halos) == len(halos)
        assert all(abs(a - b) <= 5 for preview, exported in zip(preview_halos, halos)
                   for a, b in zip(preview, exported)), (preview_halos, halos)
        report["bloom_rgb_preview"] = preview_halos
        anchored_pcm = []
        for name in ["anchor-before-move", "anchor-after-move"]:
            output = work / f"{name}.mkv"
            with (work / f"{name}.log").open("wb") as log:
                workspace.run([melt, work / f"{name}.mlt", "-consumer", f"avformat:{output}",
                               "vcodec=ffv1", "threads=2", "acodec=pcm_s24le", "ar=48000",
                               "real_time=-1", "terminate_on_pause=1"],
                              env=env, stdout=log, stderr=log, check=True, timeout=90)
            anchored_pcm.append(audio(output))
        original, relocated = anchored_pcm
        stride = 1920 * 2
        assert len(relocated) - len(original) == 27 * stride
        assert original[:20 * stride] == relocated[:20 * stride]
        assert not any(relocated[20 * stride:47 * stride])
        assert original[20 * stride:] == relocated[47 * stride:]
        report["clip_move_shutter_shift_samples"] = 27 * 1920
        assert (work / "anchor-tests.txt").is_file()
        report["clip_anchor_operations"] = (work / "anchor-tests.txt").read_text().strip()
        report["marker_drag_shutter_shift_samples"] = delay // 2
        report["shotcut_dialog_undo_redo_save_reopen_export"] = True

    (work / "results.json").write_text(json.dumps(report, indent=2) + "\n")
    print(json.dumps(report, indent=2))
    if args.bloom_gallery:
        gallery = args.bloom_gallery.resolve()
        gallery.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(source, gallery / "reference.png")
        for amount in levels:
            name = f"bloom-{amount:03d}.png"
            shutil.copyfile(work / name, gallery / name)
        shutil.copyfile(work / "results.json", gallery / "results.json")
    workspace.success()
    print(workspace.report_path)


if __name__ == "__main__":
    main()
