# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Exercise the normal cadence dialog in the cumulative AppImage."""
import argparse
from fractions import Fraction
import json
import os
from pathlib import Path
import shutil
import sys

from adaptive_cadence_quick import CFR, encode_cfr, encode_schedule
from fixtures import build as build_focused
from media import require, sha256, write_json
from workspace import Workspace


WIDTH, HEIGHT = 160, 96
REPAIR = {"repair-60-to-30": (60, 2, 1, 481, "mp4", 10),
          "repair-30-to-25": (30, 6, 3, 480, "mkv", 8)}


def repair_fixture(work, name, spec):
    rate, period, phase, count, container, depth = spec
    source = work.path/f"{name}.{container}"
    frames, originals = bytearray(), []
    current = -1
    for i in range(count):
        repeat = i > 0 and i % period == phase
        if not repeat:
            current += 1
            originals.append(current)
        # A visible frame number and an alternating background survive lossy AV1.
        # The repeated pictures differ by one luma level from their predecessor.
        barcode = b"".join(bytes([220 if current & (1 << bit) else 32])*16 for bit in range(10))
        fill = (180 if current % 2 else 55) + repeat
        frames.extend(barcode*32 + bytes([fill])*(WIDTH*(HEIGHT-32)))
    args = ["ffmpeg", "-v", "error", "-f", "rawvideo", "-pixel_format", "gray", "-video_size", f"{WIDTH}x{HEIGHT}",
            "-framerate", str(rate), "-i", "pipe:0"]
    for frequency in (440, 660):
        args += ["-f", "lavfi", "-i", f"sine=frequency={frequency}:sample_rate=48000:duration={count/rate:.8f}"]
    args += ["-map", "0:v", "-map", "1:a", "-map", "2:a", "-vf", "setsar=4/3",
             "-c:v", "libsvtav1" if depth == 10 else "libx264",
             *([] if depth == 10 else ["-threads:v", "4"]), "-preset", "12" if depth == 10 else "ultrafast",
             *([] if depth == 8 else ["-svtav1-params", "lp=2"]),
             "-pix_fmt", "yuv420p10le" if depth == 10 else "yuv420p", "-color_range", "tv",
             "-colorspace", "bt709", "-color_primaries", "bt709", "-color_trc", "bt709",
             "-c:a", "aac" if container == "mp4" else "pcm_s16le", str(source)]
    work.run(args, input=frames, capture_output=True, check=True, timeout=120)
    return source, originals


def check_repair(work, source, output, originals, spec):
    rate, period, _, count, _, depth = spec
    output_rate = Fraction(rate*(period-1), period)
    probe = work.run(["ffprobe", "-v", "error", "-select_streams", "v:0", "-show_frames", "-show_streams",
                      "-show_entries", "stream=r_frame_rate,time_base,codec_name,pix_fmt,sample_aspect_ratio:"
                      "frame=pts,duration", "-of", "json", output], capture_output=True, check=True, timeout=40)
    data = json.loads(probe.stdout)
    video, = data["streams"]
    tick = Fraction(video["time_base"])
    frames = data["frames"]
    require(len(frames) == len(originals) and video["codec_name"] == "av1" and
            video["sample_aspect_ratio"] == "4:3" and
            video["pix_fmt"] == ("yuv420p10le" if depth == 10 else "yuv420p"), "Output video properties changed")
    require(all(abs(row["pts"]*tick-i/output_rate) <= tick for i, row in enumerate(frames)), "Output PTS drift")
    end = (frames[-1]["pts"]+frames[-1]["duration"])*tick
    require(abs(end-Fraction(count, rate)) <= tick, "Video duration changed")
    raw = work.run(["ffmpeg", "-v", "error", "-i", output, "-map", "0:v:0", "-an", "-pix_fmt", "gray",
                    "-c:v", "rawvideo", "-threads:v", "1", "-f", "rawvideo", "pipe:1"],
                   capture_output=True, check=True, timeout=60).stdout
    size = WIDTH*HEIGHT
    codes = [sum(1 << bit for bit in range(10) if raw[start+16*WIDTH+bit*16+8] > 128)
             for start in range(0, len(raw), size)]
    require(codes == originals, "Retained images were reordered, duplicated or removed")

    def audio(path):
        return work.run(["ffmpeg", "-v", "error", "-i", path, "-map", "0:a", "-c:a", "pcm_f32le",
                         "-f", "streamhash", "-hash", "sha256", "pipe:1"],
                        capture_output=True, check=True, timeout=40).stdout

    require(audio(source) == audio(output) and len(audio(output).splitlines()) == 2, "Audio payload changed")
    return dict(frames=len(frames), rate=str(output_rate), duration=str(end), audio_tracks=2,
                retained_original_order=True, source_unchanged=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    target = parser.add_mutually_exclusive_group(required=True)
    target.add_argument('--image', type=Path)
    target.add_argument('--appdir', type=Path)
    parser.add_argument('--case', action='append', help='Run only the named GUI case, repeatable')
    args = parser.parse_args()
    work = Workspace('adaptive-cadence', 'cadence-appimage')

    def case(name, kind, **settings):
        return dict(name=name, kind=kind, **settings)

    cases = [case('auto-2160p60', '4k-h264-short', period='2', timed=True, repeat=True),
             case('manual-2', '4k-h264-short', period='2', timed=True, mode=2),
             case('manual-wrong-6', '4k-h264-short', period='2', wrong=True, mode=6),
             case('manual-5-6', 'motif-5-6', period='11', mode=-2),
             case('phase-switch', 'phase-switch'),
             case('intact-cfr', 'intact'), case('intact-vfr', 'vfr-intact'), case('static', 'static'),
             case('cancel-and-repeat', '4k-h264-short', cancel=True),
             case('verification-and-approval', 'verified', period='7', workflow=True),
             case('repair-60-to-30', 'repair-60-to-30', period='2', phase='1', workflow=True, replacement=True),
             case('repair-30-to-25', 'repair-30-to-25', period='6', phase='3', workflow=True)]
    if args.case:
        cases = [row for row in cases if row['name'] in args.case]
        require({row['name'] for row in cases} == set(args.case), 'Unknown GUI case')
    files = {}
    oracles = {}
    scheduled = {'motif-5-6': 'P02', 'phase-switch': 'P04', 'vfr-intact': 'P08'}
    for row in cases:
        kind = row.pop('kind')
        if kind not in files:
            if kind == 'verified':
                focused = work.path/'workflow'
                manifest = build_focused(work, focused, ('P01',))
                files[kind] = focused/manifest['P01']['variants']['lossless']
            elif kind in scheduled:
                files[kind] = encode_schedule(work, kind, scheduled[kind])[0]
            elif kind in REPAIR:
                files[kind], oracles[kind] = repair_fixture(work, kind, REPAIR[kind])
            else:
                files[kind] = encode_cfr(work, kind, CFR[kind])[0]
        row['file'] = files[kind].relative_to(work.path).as_posix()
        if kind in REPAIR:
            row['output'] = f"{kind}-clean.{REPAIR[kind][4]}"
    source_hashes = {k: sha256(v) for k, v in files.items()}
    write_json(work.path/'cases.json', cases)
    binary = args.image.resolve() if args.image else args.appdir.resolve()/'AppRun'
    tools = work.path/'system-tools'
    tools.mkdir()
    for name in ('mkdir', 'dirname', 'readlink'):
        tools.joinpath(name).symlink_to(shutil.which(name))
    tmp = work.path/'runtime-tmp'
    tmp.mkdir()
    appdata = work.path/'appdata'
    appdata.mkdir()
    (appdata/'shotcut.ini').write_text('language=de\n[player]\nprofile=atsc_1080p_30\noldVideoOutput=true\n')
    env = dict(os.environ, PATH=str(tools), PYTHONHOME='/invalid-external-python',
               PYTHONPATH='/invalid-external-modules', TMPDIR=str(tmp),
               APPIMAGE_EXTRACT_AND_RUN='1', SHOTCUT_WATCHDOG='1',
               QT_QPA_PLATFORM='offscreen', QT_QUICK_BACKEND='software', SDL_AUDIODRIVER='dummy',
               SHOTCUT_NANOTANK_APPDATA=str(appdata), NANOTANK_INTEGRATION_SELFTEST='1',
               NANOTANK_CADENCE_SELFTEST='1', NANOTANK_INTEGRATION_WORK=str(work.path))
    env.pop('APPDIR', None)
    with (work.path/'application.log').open('wb') as log:
        completed = work.run([str(binary)], env=env, stdout=log, stderr=log, timeout=300)
    if completed.returncode:
        # Expose only the deliberately path-free test error, not the application log.
        for line in (work.path/'application.log').read_text(errors='replace').splitlines():
            if 'Adaptive cadence GUI test: ' in line:
                print(line[line.index('Adaptive cadence GUI test: '):], file=sys.stderr)
        raise RuntimeError(f'Shotcut integration test failed, run {work.id}')
    result = json.loads((work.path/'app-results.json').read_text())
    require(len(result) == len(cases), 'Incomplete packaged GUI test run')
    require(all(sha256(path) == source_hashes[key] for key, path in files.items()), 'Source bytes changed')
    require(not any(tmp.glob('shotcut-cadence-*')), 'An abandoned cadence session remains')
    require(not any(work.path.glob('.shotcut-cadence-*')), 'An abandoned partial export remains')
    repairs = {row["name"]: check_repair(work, files[row["name"]], work.path/row["output"],
                oracles[row["name"]], REPAIR[row["name"]]) for row in cases if row.get("output")}
    if repairs:
        write_json(work.path/'repair-results.json', repairs)
        print(json.dumps(repairs), flush=True)
    for row in result:
        print(row['case'], row['click_to_hypothesis_ms'], row['click_to_visible_diagnosis_ms'],
              row['max_gui_timer_gap_ms'], flush=True)
    work.success()
    print(f'Report test-work/reports/{work.id}', flush=True)


if __name__ == '__main__':
    main()
