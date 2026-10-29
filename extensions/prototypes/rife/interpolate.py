#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Constant-duration CFR RIFE prototype. No Shotcut or user settings are changed."""
import argparse
from fractions import Fraction
import hashlib
import json
import os
import re
from pathlib import Path
import shutil
import subprocess
import tempfile


def run(argv, log=None):
    result = subprocess.run([str(x) for x in argv], stdin=subprocess.DEVNULL,
                            stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    if log:
        Path(log).write_bytes(result.stdout + result.stderr)
    if result.returncode:
        raise RuntimeError(f"Command failed ({result.returncode}): {argv[0]}\n"
                           + result.stderr.decode(errors='replace')[-4000:])
    return result.stdout


def probe(path, frames=False, *, count_frames=False):
    # Metadata must never imply decoding/counting a complete source movie.
    return json.loads(run(['ffprobe', '-v', 'error',
                          *(['-show_frames'] if frames else []),
                          *(['-count_frames'] if count_frames else []),
                          '-show_streams', '-show_format', '-of', 'json', path]))


def seconds(value):
    # FFmpeg accepts decimal seconds, not rational command-line timestamps.
    return f'{float(value):.9f}'


def stage(work, percent, text, **values):
    temp = work/'stage.tmp'
    temp.write_text(json.dumps(dict(percent=percent, stage=text, **values)))
    temp.replace(work/'stage.json')


def analyze_range(path, start, duration, end_context, info=None, notify=lambda *_args, **_kw: None):
    info = info if info is not None else probe(path)
    video = next(s for s in info['streams'] if s['codec_type'] == 'video')
    rates = [Fraction(video[k]) if video.get(k) not in (None, '0/0', 'N/A') else Fraction(0)
             for k in ('r_frame_rate', 'avg_frame_rate')]
    fps = rates[0] if rates[0] > 0 else rates[1]
    if fps <= 0 or (rates[1] > 0 and rates[1] != fps):
        raise ValueError('This prototype requires constant frame rate (CFR)')
    # Cover the requested project cut on the source grid, including its left
    # neighbour. RIFE sees original frames; only its dense result is resampled.
    first = int(start*fps)
    stop = -(-(start+duration)*fps // 1)
    count = int(stop-first)
    if count < 2:
        raise ValueError('Selected interval must contain at least two source frames')
    tick = Fraction(video['time_base'])
    tolerance = max(tick, Fraction(1, 100000))
    if tolerance >= 1/(4*fps):
        raise ValueError('Video timestamp resolution is too coarse for exact frame selection')
    if video.get('start_pts') is not None:
        origin = int(video['start_pts'])*tick
    elif video.get('start_time') is not None:
        origin = Fraction(video['start_time'])
    else:
        raise ValueError('Video start timestamp is missing; cannot select an exact source interval')
    requested_target = origin+start
    target = origin+Fraction(first, 1)/fps
    # ffprobe seeks to the preceding keyframe. Filter its bounded preroll by
    # absolute PTS; do not treat the first returned frame as the requested in-point.
    lo = max(origin, target-tolerance)
    count = int(count)
    attempts, total_frames = 0, 0
    # Some B-frame streams need a future reference packet before the requested
    # final display frame can be emitted. Extend only this bounded lookahead,
    # never fall back to scanning the complete source.
    for guard in (2, 4, 8, 16, 32):
        hi = target+duration+guard/fps+tolerance
        notify(4, f'Zeitstempel des Quellbereichs prüfen · Decoder-Kontext {guard} Bilder',
               source_frames=count)
        data = json.loads(run(['ffprobe', '-v', 'error', '-select_streams', 'v:0',
                              '-read_intervals', f'{seconds(lo)}%{seconds(hi)}',
                              '-show_frames', '-show_entries',
                              'frame=best_effort_timestamp,best_effort_timestamp_time',
                              '-of', 'json', path]))
        attempts += 1
        total_frames += len(data.get('frames', []))
        pts = []
        for frame in data.get('frames', []):
            value = (int(frame['best_effort_timestamp'])*tick
                     if 'best_effort_timestamp' in frame else Fraction(frame['best_effort_timestamp_time']))
            if target-tolerance <= value < hi:
                pts.append(value)
        if len(pts) >= count+1 or not video.get('has_b_frames', 0):
            break
    if len(pts) < count:
        raise ValueError('Selected interval exceeds available video frames or has missing timestamps')
    # One container tick allows ordinary MKV millisecond quantization (e.g. 29.97fps).
    # Reject actual VFR/discontinuities, independently of the project cut grid.
    for i, value in enumerate(pts[:count+1]):
        if abs(value-(target+Fraction(i, 1)/fps)) > tolerance:
            raise ValueError('Variable/discontinuous video timestamps in the selected range/context are unsupported')
    context = bool(end_context and len(pts) > count)
    extracted = count+int(context)
    return dict(info=info, fps=fps, count=count, target=target, tolerance=tolerance,
                context=context, requested_target=requested_target, offset=requested_target-target,
                requested_duration=duration, input_origin=Fraction(info.get('format', {}).get('start_time', '0')),
                pts=pts[:extracted], analyzed_frames=len(data.get('frames', [])),
                probe_attempts=attempts, total_analyzed_frames=total_frames, decode_guard_frames=guard)


def extract_range(path, work, analysis):
    fps, count, target = analysis['fps'], len(analysis['pts']), analysis['target']
    tolerance = analysis['tolerance']
    # Seek before the quantized target, preserve absolute timestamps, and trim
    # there. Accurate seek alone can discard a rounded-down 29.97fps MKV frame.
    lo = analysis['pts'][0]-tolerance
    hi = analysis['pts'][-1]+1/fps-tolerance
    source = work/'source'
    source.mkdir()
    stage(work, 6, 'Gewählten Quellbereich und Endkontext extrahieren', source_frames=count)
    run(['ffmpeg', '-v', 'info', '-n', '-copyts',
         '-ss', seconds(lo-analysis['input_origin']), '-t', seconds((analysis['count']+analysis['decode_guard_frames']+1)/fps+2*tolerance),
         '-i', path, '-map', '0:v:0', '-an',
         '-vf', f'trim=start={seconds(lo)}:end={seconds(hi)},showinfo,setpts=PTS-STARTPTS',
         '-frames:v', str(count), '-fps_mode', 'passthrough', '-start_number', '1',
         source/'%08d.png'], work/'extract.log')
    if len(list(source.glob('*.png'))) != count:
        raise RuntimeError('Source extraction frame count mismatch')
    log = (work/'extract.log').read_text(errors='replace')
    timebase = re.search(r'config in time_base:\s*(\d+)/(\d+)', log)
    values = re.findall(r'\bn:\s*\d+\s+pts:\s*(-?\d+)\s+pts_time:', log)
    if not timebase or len(values) < count:
        raise RuntimeError('Extracted source timestamps could not be verified')
    tick = Fraction(int(timebase[1]), int(timebase[2]))
    actual = [int(v)*tick for v in values[:count]]
    if any(abs(a-b) > Fraction(1, 100000) for a,b in zip(actual, analysis['pts'])):
        raise RuntimeError('Decoded source in/out do not match the analyzed timestamps')
    return source


def digest(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--input', type=Path, required=True)
    p.add_argument('--start', type=Fraction, required=True, help='Exact selected seconds')
    p.add_argument('--duration', type=Fraction, required=True, help='Exact selected seconds')
    p.add_argument('--factor', type=int, choices=[2, 4, 8, 16], required=True)
    p.add_argument('--output', type=Path, required=True, help='New .mov file (ProRes HQ)')
    p.add_argument('--rife-bin', type=Path, required=True)
    p.add_argument('--model', type=Path, required=True)
    p.add_argument('--gpu', type=int, default=0, help='Explicit device; default 0, no tuning')
    p.add_argument('--audio', choices=['copy', 'pcm', 'auto'], default='copy',
                   help='copy packets, or explicitly decode/trim lossless PCM for exact cuts')
    p.add_argument('--work-dir', type=Path, required=True, help='New directory; kept for audit')
    p.add_argument('--end-context', action='store_true',
                   help='Use the next source frame for the last interval when available')
    a = p.parse_args()
    a.input, a.output = a.input.resolve(), a.output.resolve()
    a.rife_bin, a.model = a.rife_bin.resolve(), a.model.resolve()
    work = a.work_dir.resolve()
    if not a.input.is_file() or not os.access(a.rife_bin, os.X_OK) or not a.model.is_dir():
        p.error('Source, executable RIFE binary and model directory must exist')
    if a.output.exists() or a.output.suffix.lower() != '.mov' or work.exists():
        p.error('Use a new .mov output and a new work directory; nothing is overwritten')
    if a.start < 0 or a.duration <= 0:
        p.error('Start must be nonnegative and duration positive')
    for tool in ('ffmpeg', 'ffprobe'):
        if not shutil.which(tool):
            p.error(f'Missing dependency: {tool}')
    work.mkdir(parents=True)
    stage(work, 3, 'Quell-Metadaten lesen (ohne vollständige Framezählung)')
    analysis = analyze_range(a.input, a.start, a.duration, a.end_context,
                             notify=lambda *args, **kw: stage(work, *args, **kw))
    info, fps, count = analysis['info'], analysis['fps'], analysis['count']
    context = analysis['context']
    extracted_count = len(analysis['pts'])
    source = extract_range(a.input, work, analysis)
    current = source
    factor = 1
    while factor < a.factor:
        factor *= 2
        target = work / f'x{factor}'
        target.mkdir()
        print(f'RIFE {factor}x: expecting {extracted_count * factor} frames', flush=True)
        run([a.rife_bin, '-i', current, '-o', target, '-m', a.model,
             '-g', str(a.gpu), '-j', '2:2:2', '-f', '%08d.png'], work/f'rife-x{factor}.log')
        frames = sorted(target.glob('*.png'))
        expected = extracted_count * factor
        if [f.name for f in frames] != [f'{i:08d}.png' for i in range(1, expected+1)]:
            raise RuntimeError(f'RIFE {factor}x: wrong count or numbering')
        # Preserve originals exactly, and explicitly hold the final source sample.
        for i in range(extracted_count):
            shutil.copyfile(source/f'{i+1:08d}.png', target/f'{i*factor+1:08d}.png')
        for i in range((extracted_count-1)*factor+2, expected+1):
            shutil.copyfile(source/f'{extracted_count:08d}.png', target/f'{i:08d}.png')
        current = target
    dense_fps = fps * a.factor
    normalized = analysis['offset'] != 0 or a.duration*fps != count
    output_count = int(-(-a.duration*dense_fps // 1)) if normalized else count*a.factor
    out_fps = Fraction(output_count, 1)/a.duration if normalized else dense_fps
    audio_mode = ('pcm' if normalized else 'copy') if a.audio == 'auto' else a.audio
    audio = any(s['codec_type'] == 'audio' for s in info['streams'])
    if context:
        # Limit the image input, not the muxer: -frames:v can end audio early.
        delivery = work/'delivery'
        delivery.mkdir()
        for i in range(1, count*a.factor+1):
            os.link(current/f'{i:08d}.png', delivery/f'{i:08d}.png')
        current = delivery
    # A temporary MOV prevents an unsuccessful validation from publishing a final file.
    with tempfile.TemporaryDirectory(prefix='mux-', dir=work) as tmp:
        temp = Path(tmp)/'result.mov'
        cmd = ['ffmpeg', '-v', 'error', '-n', '-framerate', str(dense_fps),
               '-start_number', '1', '-i', current/'%08d.png']
        if audio:
            cmd += ['-ss', seconds(analysis['requested_target']-analysis['input_origin']),
                    '-t', seconds(a.duration), '-i', a.input]
        if normalized:
            # Shift the dense RIFE sequence by the exact cut offset, sample on
            # a uniform output grid, then cap the selected duration exactly.
            cmd += ['-vf', f'setpts=PTS-{seconds(analysis["offset"])}/TB,'
                    f'fps=fps={out_fps}:start_time=0:round=near,'
                    f'trim=end_frame={output_count},setpts=PTS-STARTPTS']
        cmd += ['-map', '0:v:0', '-c:v', 'prores_ks', '-profile:v', '3',
                '-pix_fmt', 'yuv422p10le', '-fps_mode', 'passthrough',
                '-video_track_timescale', str(out_fps.numerator), '-map_metadata', '-1']
        if audio:
            cmd += ['-map', '1:a', '-c:a', 'copy' if audio_mode == 'copy' else 'pcm_s24le']
        cmd += [temp]
        run(cmd, work/'encode.log')
        result = probe(temp, True)
        out_video = next(s for s in result['streams'] if s['codec_type'] == 'video')
        output_frames = [f for f in result['frames'] if f['media_type'] == 'video']
        if len(output_frames) != output_count or Fraction(out_video['avg_frame_rate']) != out_fps:
            raise RuntimeError('Output frame count/rate mismatch')
        if abs(Fraction(out_video['duration']) - a.duration) > Fraction(1,100000):
            raise RuntimeError('Output video duration mismatch')
        for i, f in enumerate(output_frames):
            if f.get('pict_type') == 'B' or not f.get('key_frame'):
                raise RuntimeError('Output is not all-intra')
            if abs(Fraction(f['best_effort_timestamp_time']) - Fraction(i,1)/out_fps) > Fraction(1,100000):
                raise RuntimeError('Output timestamp mismatch')
        audio_durations = [float(s['duration']) for s in result['streams']
                           if s['codec_type'] == 'audio' and 'duration' in s]
        if any(abs(d-float(a.duration)) > 0.05 for d in audio_durations):
            raise RuntimeError('Audio duration differs by >50 ms; use --audio pcm for exact cuts')
        # Exclusive publication also protects against an output created during inference.
        with a.output.open('xb') as dst, temp.open('rb') as src:
            shutil.copyfileobj(src, dst)
    report = dict(source_seek_seconds=seconds(analysis['requested_target']-analysis['input_origin']),
                  source_absolute_in=seconds(analysis['requested_target']),
                  source_grid_in=seconds(analysis['target']), cut_offset=seconds(analysis['offset']),
                  cut_normalized=normalized,
                  analyzed_source_frames=analysis['analyzed_frames'],
                  analysis_probe_count=analysis['probe_attempts'],
                  total_analyzed_source_frames=analysis['total_analyzed_frames'], fps=str(fps), output_fps=str(out_fps), source_frames=count,
                  output_frames=len(output_frames), video_duration=out_video['duration'],
                  audio_durations=audio_durations, audio_mode=audio_mode if audio else 'none',
                  generated_between_frames=(count if context else count-1)*(a.factor-1),
                  end_context_used=context,
                  final_frame_repetitions=1 if context else a.factor,
                  rife_sha256=digest(a.rife_bin),
                  output_sha256=digest(a.output))
    (work/'ffprobe.json').write_text(json.dumps(result, indent=2)+'\n')
    (work/'report.json').write_text(json.dumps(report, indent=2)+'\n')
    print(json.dumps(report, indent=2))


if __name__ == '__main__':
    try:
        main()
    except (RuntimeError, OSError, StopIteration, ValueError, KeyError) as e:
        raise SystemExit(f'RIFE prototype: {e}')
