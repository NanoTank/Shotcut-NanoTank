#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Four-second real-media RIFE run and Shotcut/MLT review exports; no GUI."""
import argparse
from fractions import Fraction
import json
import math
import os
from pathlib import Path
import shlex
import subprocess
import sys
import xml.etree.ElementTree as ET

from interpolate import digest, probe, run
from ffv1 import progressive_ffv1


def hashes(path, stream):
    data = json.loads(run(['ffprobe', '-v', 'error', '-select_streams', stream,
                          '-show_packets', '-show_data_hash', 'sha256',
                          '-show_entries', 'packet=data_hash', '-of', 'json', path]))
    return [p['data_hash'] for p in data.get('packets', [])]


def export_reviews(source, bundle, work, ramp_start=Fraction(0), ramp_end=Fraction(99,25), full_source=False):
    info = probe(source)
    video = next(s for s in info['streams'] if s['codec_type'] == 'video')
    width, height = video['width'], video['height']
    audio = [s for s in info['streams'] if s['codec_type'] == 'audio']
    env = dict(os.environ, LD_LIBRARY_PATH=str(bundle/'lib'),
               MLT_REPOSITORY=str(bundle/'lib/mlt-7'), MLT_DATA=str(bundle/'share/mlt-7'),
               MLT_PROFILES_PATH=str(bundle/'share/mlt-7/profiles'),
               QT_QPA_PLATFORM='offscreen', QT_PLUGIN_PATH=str(bundle/'lib/qt6'),
               LADSPA_PATH=str(bundle/'lib/ladspa'),
               XDG_CONFIG_HOME=str(work/'appdata/config'),
               XDG_DATA_HOME=str(work/'appdata/data'), XDG_CACHE_HOME=str(work/'appdata/cache'))
    version = subprocess.run([str(bundle/'bin/shotcut'), '--version'], env=env,
                             stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                             check=True, timeout=30).stdout.decode().strip()
    if version != 'Shotcut 26.9.27':
        raise RuntimeError(f'Expected Shotcut 26.9.27; got {version}')
    first = int(ramp_start*25+Fraction(1,2))
    last = int(ramp_end*25+Fraction(1,2))
    if not 0 <= first < last <= 99 or last-first < 4:
        raise RuntimeError('Ramp interval must span at least four frames within 0..3.96 seconds')
    low_first = first + round((last-first)*0.4)
    low_last = first + round((last-first)*0.6)
    if first == 0 and last == 99:
        low_first, low_last = 25, 74
    keys = {0: '1', first: '1', low_first: '0.125', low_last: '0.125', last: '1', 99: '1'}
    mapping = ';'.join(f'{i}={v}' for i,v in sorted(keys.items()))
    # Fixture length only: MLT still performs all actual speed mapping/rendering.
    # After the last ramp key the speed is 1. Exact arithmetic avoids a float
    # boundary changing the number of output frames required to cover the source.
    def speed_at(position):
        ordered = sorted(keys.items())
        for (lo,a),(hi,b) in zip(ordered, ordered[1:]):
            if lo <= position <= hi:
                return Fraction(a)+(Fraction(b)-Fraction(a))*Fraction(position-lo,hi-lo)
        return Fraction(1)
    deficit = sum((1-speed_at(i) for i in range(100)), Fraction(0))
    full_count = math.ceil(100+deficit)
    results = {'version': version, 'exports': {}, 'speed_map': mapping,
               'ramp_start_seconds': first/25, 'ramp_end_seconds': last/25,
               'full_source': full_source, 'ideal_full_duration': float((100+deficit)/25)}
    for name, pitch in [('normal', None), ('ramp-pitch0', 0), ('ramp-pitch1', 1)]:
        count = full_count if full_source and pitch is not None else 100
        out = str(count-1)
        root = ET.Element('mlt', producer='timeline')
        ET.SubElement(root, 'profile', frame_rate_num='25', frame_rate_den='1',
                      width=str(width), height=str(height), progressive='1',
                      sample_aspect_num='1', sample_aspect_den='1',
                      display_aspect_num=str(width), display_aspect_den=str(height), colorspace='709')
        chain = ET.SubElement(root, 'chain', id='clip', **{'in': '0', 'out': out})
        for key, value in dict(length=str(count), resource=str(source), mlt_service='avformat', eof='pause').items():
            ET.SubElement(chain, 'property', name=key).text = value
        if pitch is not None:
            link = ET.SubElement(chain, 'link', **{'in': '0', 'out': out})
            for key, value in {'mlt_service': 'timeremap', 'shotcut:filter': 'speedForward',
                               'speed_map': mapping,
                               'image_mode': 'nearest', 'pitch': str(pitch)}.items():
                ET.SubElement(link, 'property', name=key).text = value
        playlist = ET.SubElement(root, 'playlist', id='timeline')
        ET.SubElement(playlist, 'entry', producer='clip', **{'in': '0', 'out': out})
        xml, output = work/f'{name}.mlt', work/f'{name}.mkv'
        raw = work/f'{name}.mlt-raw.mkv'
        ET.ElementTree(root).write(xml)
        print(f'MLT export {name}', flush=True)
        with (work/f'{name}.log').open('wb') as log:
            subprocess.run([str(bundle/'bin/melt'), str(xml), '-consumer', f'avformat:{raw}',
                            'vcodec=ffv1', 'acodec=pcm_s24le', 'pix_fmt=yuv422p',
                            'progressive=1', 'top_field_first=0',
                            'real_time=-1', 'threads=1', 'f=matroska'], env=env,
                           stdin=subprocess.DEVNULL, stdout=log, stderr=subprocess.STDOUT,
                           timeout=1800, check=True)
        check = progressive_ffv1(raw, output)
        frames = [f for f in check['frames'] if f['media_type'] == 'video']
        out_video = next(s for s in check['streams'] if s['codec_type'] == 'video')
        if len(frames) != count or Fraction(out_video['avg_frame_rate']) != 25:
            raise RuntimeError(f'{name}: wrong frame count/rate')
        if any(abs(float(f['best_effort_timestamp_time'])-i/25) > 0.001 for i,f in enumerate(frames)):
            raise RuntimeError(f'{name}: nonuniform video timestamps')
        af = [f for f in check['frames'] if f['media_type'] == 'audio']
        sample_count = sum(f['nb_samples'] for f in af)
        if audio and sample_count != count*1920:
            raise RuntimeError(f'{name}: expected {count*1920} audio samples, got {sample_count}')
        (work/f'{name}-ffprobe.json').write_text(json.dumps(check, indent=2)+'\n')
        results['exports'][name] = {'video_frames': len(frames), 'fps': 25,
                                    'audio_samples': sample_count, 'duration': count/25,
                                    'audio_scope': 'MLT selected source audio stream, 48 kHz',
                                    'source_scope': 'full 4 s' if pitch is None or full_source else 'front portion of source',
                                    'field_order': out_video['field_order']}
    # Full-file streaming hashes avoid buffering HD/4K decoded videos in memory.
    def video_hash(path):
        data = run(['ffmpeg', '-v', 'error', '-i', path, '-map', '0:v:0',
                    '-pix_fmt', 'yuv422p', '-f', 'hash', '-hash', 'sha256', '-'])
        return data.decode().strip()
    if video_hash(work/'ramp-pitch0.mkv') != video_hash(work/'ramp-pitch1.mkv'):
        raise RuntimeError('Pitch compensation changed video')
    results['pitch_video_equal'] = True
    (work/'exports.json').write_text(json.dumps(results, indent=2)+'\n')
    launch = ['#!/usr/bin/env bash', 'set -euo pipefail']
    for key in ['XDG_CONFIG_HOME', 'XDG_DATA_HOME', 'XDG_CACHE_HOME']:
        launch.append(f'export {key}={shlex.quote(env[key])}')
    launch.append('DEFAULT_PROJECT='+shlex.quote(str(work/'ramp-pitch1.mlt')))
    launch.append('exec '+shlex.quote(str(bundle/'shotcut'))+' --appdata '+
                  shlex.quote(str(work/'appdata/shotcut'))+' "${1:-$DEFAULT_PROJECT}"')
    (work/'open-review.sh').write_text('\n'.join(launch)+'\n')
    return results


def main():
    root = Path(__file__).resolve().parents[3]
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--input', type=Path, required=True)
    p.add_argument('--start', type=Fraction, required=True, help='Seconds; rounded to nearest 25fps frame')
    p.add_argument('--work-dir', type=Path, required=True, help='New isolated review directory')
    p.add_argument('--rife-bin', type=Path, default=Path.home()/'Rife/rife/rife-ncnn-vulkan')
    p.add_argument('--model', type=Path, default=Path.home()/'Rife/rife/rife-v2.3')
    p.add_argument('--bundle', type=Path, default=root/'build/rife-phase1/squashfs-root/usr/bin')
    p.add_argument('--ramp-start', type=Fraction, default=Fraction(0), help='Output seconds relative to excerpt')
    p.add_argument('--ramp-end', type=Fraction, default=Fraction(99,25), help='Output seconds relative to excerpt')
    p.add_argument('--full-source', action='store_true', help='Extend ramp output to cover all four source seconds')
    a = p.parse_args()
    source, work, bundle = a.input.resolve(), a.work_dir.resolve(), a.bundle.resolve()
    if work.exists() or not source.is_file() or a.start < 0:
        p.error('Existing source, nonnegative start and new work directory required')
    if not 0 <= a.ramp_start < a.ramp_end <= Fraction(99,25) or a.ramp_end-a.ramp_start < Fraction(4,25):
        p.error('Ramp must span at least four frames within the four-second excerpt')
    for path in (a.rife_bin, bundle/'bin/melt', bundle/'bin/shotcut'):
        if not os.access(path, os.X_OK):
            p.error(f'Missing executable: {path}')
    if not a.model.is_dir():
        p.error(f'Missing RIFE model: {a.model}')
    info = probe(source)
    video = next(s for s in info['streams'] if s['codec_type'] == 'video')
    if Fraction(video['r_frame_rate']) != 25 or Fraction(video['avg_frame_rate']) != 25:
        p.error('This 200fps review requires a 25fps CFR source; no implicit conversion')
    if not any(s['codec_type'] == 'audio' for s in info['streams']):
        p.error('Select a source with original audio for the requested listening test')
    start = Fraction(int(a.start*25+Fraction(1,2)), 25)
    print(f'Requested start {float(a.start):.6f}s; selected frame start {float(start):.6f}s', flush=True)
    work.mkdir(parents=True)
    output = work/'interpolated-200fps.mov'
    cmd = [sys.executable, Path(__file__).with_name('interpolate.py'), '--input', source,
           '--start', str(start), '--duration', '4', '--factor', '8', '--output', output,
           '--rife-bin', a.rife_bin.resolve(), '--model', a.model.resolve(),
           '--work-dir', work/'interpolation', '--audio', 'copy', '--end-context']
    with (work/'interpolation-driver.log').open('wb') as log:
        subprocess.run([str(x) for x in cmd], stdout=log, stderr=subprocess.STDOUT, check=True)
    report = json.loads((work/'interpolation/report.json').read_text())
    # Audit unchanged compressed/PCM audio payloads against the same source cut.
    reference = work/'original-audio.mov'
    run(['ffmpeg', '-v', 'error', '-n', '-ss', str(float(start)), '-t', '4', '-i', source,
         '-map', '0:a', '-vn', '-c:a', 'copy', '-map_metadata', '-1', reference], work/'audio-copy.log')
    audio_count = len([s for s in info['streams'] if s['codec_type'] == 'audio'])
    audio_equal = []
    for i in range(audio_count):
        expected, actual = hashes(reference, f'a:{i}'), hashes(output, f'a:{i}')
        audio_equal.append(bool(expected) and expected == actual)
    if not all(audio_equal):
        raise RuntimeError('Audio packet payloads differ from the unchanged source cut')
    # Decoded RGB checks distinguish generated images from simple endpoint copies.
    frames = work/'interpolation/x8'
    original = work/'interpolation/source'
    if not all(digest(original/f'{i+1:08d}.png') == digest(frames/f'{i*8+1:08d}.png')
               for i in range(100)):
        raise RuntimeError('Original frame anchors were changed')
    def rgb_hash(path):
        return run(['ffmpeg', '-v', 'error', '-i', path, '-pix_fmt', 'rgb24',
                    '-f', 'hash', '-hash', 'sha256', '-'])
    changed = 0
    for i in range(100 if report['end_context_used'] else 99):
        lo, hi = (original/f'{i+1:08d}.png'), (original/f'{i+2:08d}.png')
        for j in range(1,8):
            image = frames/f'{i*8+j+1:08d}.png'
            # PNG compression differs across encoders, so compare decoded pixel hashes.
            # Sample first, middle and final pair to keep this audit bounded.
            if i in {0,49,99 if report['end_context_used'] else 98} and j == 4:
                changed += rgb_hash(image) not in (rgb_hash(lo), rgb_hash(hi))
    tail = [rgb_hash(frames/f'{i:08d}.png') for i in range(793,801)]
    trailing_equal = 1
    for h in reversed(tail[:-1]):
        if h != tail[-1]:
            break
        trailing_equal += 1
    report.update(requested_start=str(a.start), selected_start=str(start),
                  audio_packet_payloads_equal=audio_equal,
                  all_100_original_png_anchors_exact=True,
                  equal_tail_samples_in_last_eight=trailing_equal,
                  sampled_midpoints_differ_from_both_endpoints=changed,
                  media_provenance='local file argument; content not classified by the tool')
    (work/'review.json').write_text(json.dumps(report, indent=2)+'\n')
    export_reviews(output, bundle, work, a.ramp_start, a.ramp_end, a.full_source)
    from check_ramp import check_ramp
    checked = check_ramp(work, bundle)
    if a.full_source and not checked['covers_four_source_seconds']:
        raise RuntimeError('Full-source coverage was not verified')
    print(f'Review files ready: {work}\nOpen: bash {work}/open-review.sh')


if __name__ == '__main__':
    try:
        main()
    except (RuntimeError, OSError, ValueError, KeyError, StopIteration, subprocess.SubprocessError) as e:
        raise SystemExit(f'RIFE review failed (logs retained): {e}')
