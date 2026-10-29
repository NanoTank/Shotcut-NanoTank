#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Progressive FFV1 delivery, including independent decoded-pixel verification."""
import json

from interpolate import probe, run


def frame_hashes(path):
    data = run(['ffmpeg', '-v', 'error', '-i', path, '-map', '0:v:0',
                '-pix_fmt', 'yuv422p', '-f', 'framehash', '-hash', 'sha256', '-']).decode()
    return [line.split(',')[-1].strip() for line in data.splitlines() if not line.startswith('#')]


def field_audit(info):
    video = next(s for s in info['streams'] if s['codec_type'] == 'video')
    frames = [f for f in info['frames'] if f['media_type'] == 'video']
    return dict(field_order=video.get('field_order'), frames=len(frames),
                interlaced_frames=sum(f.get('interlaced_frame', -1) != 0 for f in frames),
                top_field_first_frames=sum(f.get('top_field_first', -1) != 0 for f in frames))


def audio_hashes(path):
    return json.loads(run(['ffprobe', '-v', 'error', '-select_streams', 'a',
                          '-show_packets', '-show_data_hash', 'sha256', '-show_entries',
                          'packet=stream_index,data_hash', '-of', 'json', path])).get('packets', [])


def progressive_ffv1(raw, output):
    """Normalize metadata only, without deinterlacing or audio processing.

    The raw MLT export is retained: timeremap omits the progressive frame property
    in the pinned MLT runtime. Consumer progressive=1 does not repair this hint.
    """
    if output.exists():
        raise RuntimeError(f'Refusing to overwrite {output}')
    before = field_audit(probe(raw, True))
    run(['ffmpeg', '-v', 'error', '-n', '-i', raw, '-map', '0:v:0', '-map', '0:a?',
         '-vf', 'setfield=prog', '-field_order', 'progressive', '-c:v', 'ffv1',
         '-pix_fmt', 'yuv422p', '-c:a', 'copy', output], output.with_suffix('.normalize.log'))
    info = probe(output, True)
    after = field_audit(info)
    equal = frame_hashes(raw) == frame_hashes(output)
    audio_equal = audio_hashes(raw) == audio_hashes(output)
    report = dict(before=before, after=after, decoded_frames_equal=equal,
                  audio_packets_equal=audio_equal)
    output.with_suffix('.progressive.json').write_text(json.dumps(report, indent=2)+'\n')
    if (after['field_order'] != 'progressive' or after['interlaced_frames']
            or after['top_field_first_frames'] or not equal or not audio_equal
            or before['frames'] != after['frames']):
        raise RuntimeError(f'Progressive FFV1 verification failed: {output}')
    return info
