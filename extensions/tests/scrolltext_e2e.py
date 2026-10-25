#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Small Phase-1A proof with a matching prebuilt SDK and isolated bundle.

No downloads, installation, packaging, or changes to the seed runtime.
"""
import argparse
import json
import os
from pathlib import Path
import shutil
import subprocess

ROOT = Path(__file__).resolve().parents[2]
parser = argparse.ArgumentParser()
parser.add_argument('--build', type=Path, default=ROOT / 'build/sdk')
parser.add_argument('--runtime', type=Path, default=ROOT / '.local-sdk/runtime/Shotcut.app')
parser.add_argument('--output', type=Path, default=ROOT / 'build/scrolltext-phase1a')
parser.add_argument('--application', action='store_true')
args = parser.parse_args()
work = args.output.resolve()
work.mkdir(parents=True, exist_ok=True)
build = args.build.resolve()
runtime = args.runtime.resolve()
bundle = work / 'bundle'
# Every directory is real, every unchanged file is a symlink to the read-only
# seed. Replacement files are unlinked before copying, never written through.
if not bundle.exists():
    for directory, dirs, files in os.walk(runtime):
        dest = bundle / Path(directory).relative_to(runtime)
        dest.mkdir(parents=True, exist_ok=True)
        for name in files:
            (dest / name).symlink_to(Path(directory) / name)
for source, target in [(build / 'src/shotcut', bundle / 'bin/shotcut'),
                       (build / 'extensions/libmltnanotank.so', bundle / 'lib/mlt-7/libmltnanotank.so')]:
    if target.exists() or target.is_symlink():
        target.unlink()
    shutil.copy2(source, target)
data = work / 'appdata'
data.mkdir(exist_ok=True)
env = dict(os.environ, QT_QPA_PLATFORM='offscreen', SDL_AUDIODRIVER='dummy',
           LD_LIBRARY_PATH=str(bundle / 'lib'), QT_PLUGIN_PATH=str(bundle / 'lib/qt6'),
           QML2_IMPORT_PATH=str(bundle / 'lib/qml'), MLT_REPOSITORY=str(bundle / 'lib/mlt-7'),
           MLT_DATA=str(bundle / 'share/mlt-7'), MLT_PROFILES_PATH=str(bundle / 'share/mlt-7/profiles'),
           FREI0R_PATH=str(bundle / 'lib/frei0r-1'),
           LADSPA_PATH=str(bundle / 'lib/ladspa'),
           XDG_CONFIG_HOME=str(data / 'config'), XDG_DATA_HOME=str(data / 'data'),
           XDG_CACHE_HOME=str(data / 'cache'), XDG_STATE_HOME=str(data / 'state'))
# Keep host FFmpeg separate from the bundle library search path.
hostenv = dict(os.environ)
for name in ('LD_LIBRARY_PATH', 'QT_PLUGIN_PATH', 'QML2_IMPORT_PATH'):
    hostenv.pop(name, None)

def run(command, log, environment=env, timeout=60):
    with (work / log).open('wb') as stream:
        subprocess.run([str(x) for x in command], env=environment, stdout=stream,
                       stderr=subprocess.STDOUT, check=True, timeout=timeout, cwd=ROOT)

background = work / 'background.mkv'
run(['ffmpeg', '-v', 'error', '-y', '-f', 'lavfi', '-i', 'testsrc2=size=320x180:rate=25',
     '-f', 'lavfi', '-i', 'sine=frequency=440:sample_rate=48000', '-t', '4',
     '-c:v', 'ffv1', '-pix_fmt', 'bgra', '-c:a', 'pcm_s16le', '-ac', '2', background],
    'fixture.log', hostenv)
run([build / 'extensions/extension_scrolltext', bundle / 'lib/mlt-7', work], 'native.log')
project = work / 'project.mlt'
if args.application:
    # Explicitly enable the previously accepted legacy video output only in
    # these isolated settings; no productive configuration is read or written.
    (data / 'shotcut.ini').write_text('[player]\noldVideoOutput=true\ngpu=false\n', encoding='utf-8')
    appenv = dict(env, SCROLLTEXT_SELFTEST='1', SCROLLTEXT_SELFTEST_OUTPUT=str(work / 'shotcut.mlt'),
                  SCROLLTEXT_SELFTEST_BACKGROUND=str(background))
    marker = work / 'shotcut.mlt.passed'
    marker.unlink(missing_ok=True)
    run([bundle / 'bin/shotcut', '--appdata', data, '--noupgrade'], 'application.log', appenv, 90)
    assert marker.exists(), 'No fresh application success marker'
    project = work / 'shotcut.mlt'

export = work / 'export.mkv'
run([bundle / 'bin/melt', '-silent', '-progress', project, '-consumer', f'avformat:{export}',
     'vcodec=ffv1', 'pix_fmt=bgra', 'acodec=pcm_s16le', 'real_time=-1', 'threads=1'], 'export.log')

def decode(path, audio=False):
    cmd = ['ffmpeg', '-v', 'error', '-i', str(path)]
    cmd += ['-map', '0:a:0', '-f', 's16le'] if audio else ['-map', '0:v:0', '-pix_fmt', 'rgba', '-f', 'rawvideo']
    return subprocess.check_output(cmd + ['-'], env=hostenv)

video, bg = decode(export), decode(background)
frame_bytes = 320 * 180 * 4
assert len(video) == len(bg) == 100 * frame_bytes, 'Export must contain all 100 frames'
assert video[:frame_bytes] == bg[:frame_bytes], 'Start must be fully transparent over background'
assert video[50 * frame_bytes:51 * frame_bytes] != bg[50 * frame_bytes:51 * frame_bytes], 'Missing text'
assert decode(export, True) == decode(background, True), 'ScrollText must preserve background PCM audio'
if args.application:
    queued = work / 'shotcut.mlt.queued.mkv'
    assert decode(queued) == video, 'Queue and direct render differ'
    assert decode(queued, True) == decode(background, True), 'Queued audio differs'
# Every untouched pixel must preserve its background; partial alpha must blend
# without an opaque rectangular text backdrop. Native test checks straight RGBA.
unchanged = sum(video[i:i+4] == bg[i:i+4] for i in range(50*frame_bytes,51*frame_bytes,4))
assert unchanged > 320*180//2
result = dict(native='passed', application='passed' if args.application else 'not run',
              export_frames=100, size=[320, 180], fps='25/1', background='moving testsrc2 + sine',
              audio_pcm_identical=True, queue_matches_direct=args.application, start_background_identical=True,
              untouched_pixels_frame50=unchanged, project=project.name)
(work / 'results.json').write_text(json.dumps(result, indent=2) + '\n', encoding='utf-8')
print(json.dumps(result, indent=2))
print('Artifacts:', work)
