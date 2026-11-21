#!/usr/bin/python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Verify the Fade Through White graph, preview and exported picture/audio."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess

from workspace import Workspace

ROOT = Path(__file__).resolve().parents[2]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build', type=Path, default=ROOT / 'build/local')
    parser.add_argument('--keep-for-review', action='store_true')
    args = parser.parse_args()
    build = args.build.resolve()
    work = Workspace('fade-through-white', 'export', manual=args.keep_for_review)
    env = dict(os.environ, QT_QPA_PLATFORM='offscreen',
               MLT_REPOSITORY=str(build / 'extensions/repository'),
               XDG_CONFIG_HOME=str(work.path / 'config'), XDG_DATA_HOME=str(work.path / 'data'),
               XDG_CACHE_HOME=str(work.path / 'cache'))

    def run(*command, capture=False):
        with (work.path / 'commands.log').open('ab') as log:
            return work.run(command, cwd=work.path, env=env, stderr=log,
                            stdout=subprocess.PIPE if capture else log, timeout=120,
                            check=True).stdout

    for name, color, tone in [('a', '0x903010', 440), ('b', '0x103078', 880)]:
        run('ffmpeg', '-v', 'error', '-f', 'lavfi', '-i', f'color={color}:s=64x36:r=25',
            '-f', 'lavfi', '-i', f'sine=f={tone}:r=48000', '-t', '1', '-c:v', 'ffv1',
            '-c:a', 'pcm_s16le', f'{name}.mkv')
    report = {}
    cases = [(160, 90, fps, frames)
             for fps, lengths in [(25, [3, 5, 6, 8]), (30, [3, 6, 7, 9]),
                                  (50, [5, 10, 11, 15]), (60, [6, 12, 13, 18])]
             for frames in lengths]
    cases += [(1920, 1080, 25, 5), (3840, 2160, 50, 10)]
    cases = [(*case, '') for case in cases]
    for color in ['#FEFEFE', '#FFFFFF', '#000000', '#FF0000', '#4287D2']:
        cases += [(160, 90, 25, 5, color), (160, 90, 60, 12, color)]
    cases += [(1920, 1080, 25, 5, '#FF0000'), (3840, 2160, 50, 10, '#4287D2')]
    for width, height, fps, duration, color in cases:
        prefix = f'{height}-{fps}-{duration}-{color[1:] or "legacy"}'
        target = bytes.fromhex(color[1:] or 'FFFFFF')
        run(str(build / 'extensions/extension_fade_through_white'), env['MLT_REPOSITORY'],
            str(work.path), *map(str, (width, height, fps, duration)), color)
        audio = {}
        for kind in ['white', 'dissolve']:
            name = f'{prefix}-{kind}'
            run('melt', f'{name}.mlt', '-consumer', f'avformat:{name}.mkv', 'vcodec=ffv1',
                'pix_fmt=bgr0', 'acodec=pcm_s16le', 'frequency=48000', 'real_time=-1',
                'threads=2', 'progress=0')
            audio[kind] = run('ffmpeg', '-v', 'error', '-i', f'{name}.mkv', '-map', '0:a:0',
                              '-f', 's16le', '-', capture=True)
        assert audio['white'] == audio['dissolve'] and any(audio['white']), prefix

        first = 25 - duration
        last = first + duration - 1
        sample = f"select='between(n,{first},{last})'"
        pixels = run('ffmpeg', '-v', 'error', '-i', f'{prefix}-white.mkv', '-map', '0:v:0',
                     '-vf', sample, '-fps_mode', 'passthrough', '-pix_fmt', 'rgb24',
                     '-f', 'rawvideo', '-', capture=True)
        size = width * height * 3
        assert len(pixels) == size * duration, prefix
        a, b = pixels[:3], pixels[-3:]
        assert a[0] > a[2] + 40 and b[2] > b[0] + 40, prefix
        endpoints = run('ffmpeg', '-v', 'error', '-i', f'{prefix}-dissolve.mkv', '-map',
                        '0:v:0', '-vf', f"select='eq(n,{first - 1})+eq(n,{last + 1})'",
                        '-fps_mode', 'passthrough', '-pix_fmt', 'rgb24', '-f', 'rawvideo', '-',
                        capture=True)
        assert len(endpoints) == 2 * size and endpoints[:3] == a and endpoints[-3:] == b, prefix
        samples = []
        for n in range(duration):
            incoming = n >= duration // 2
            peak = duration // 2 - 0.5
            phase_length = duration - 1 - peak if incoming else peak
            white = 1 - (abs(n - peak) / phase_length) ** 1.5
            source = b if incoming else a
            frame = pixels[n * size:(n + 1) * size]
            expected = [round(channel * (1 - white) + tint * white)
                        for channel, tint in zip(source, target)]
            if expected == list(target) and 0 < n < duration - 1:
                expected = ([254, 254, 254] if target == b'\xff' * 3 else
                            [t + (s > t) - (s < t) for s, t in zip(source, target)])
            actual = frame[:3]
            assert frame == actual * (width * height), (prefix, n, 'uneven frame')
            assert all(abs(c - target) <= 1 for c, target in zip(actual, expected)), (prefix, n)
            assert actual != target, (prefix, n, 'generated a frame at the virtual peak color')
            if samples:
                assert list(actual) != samples[-1], (prefix, n, 'repeated frame')
            samples.append(list(actual))
        report[prefix] = {'rgb_frames': samples, 'pcm_sha256': hashlib.sha256(audio['white']).hexdigest()}
        print(f'PASS: {width}×{height} at {fps} fps, {duration} frames, {color or "legacy white"}, RGB curve and PCM match its Dissolve export')
    (work.path / 'passed.json').write_text(json.dumps(report, indent=2) + '\n')
    work.success()
    print(f'Report: {work.report_path}')


if __name__ == '__main__':
    main()
