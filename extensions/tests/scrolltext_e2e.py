#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""ScrollText Phase-1A/1B/1C proof with a matching prebuilt SDK and isolated bundle.

No downloads, installation, packaging, or changes to the seed runtime.
"""
import argparse
import hashlib
import shlex
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
from workspace import Workspace
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[2]
parser = argparse.ArgumentParser()
parser.add_argument('--build', type=Path, default=ROOT / 'build/integration-sdk')
parser.add_argument('--runtime', type=Path, default=ROOT / '.local-sdk/runtime/Shotcut.app')
parser.add_argument('--output', type=Path, help='Explicit legacy/manual path; otherwise use central automatic cleanup')
parser.add_argument('--keep-for-review',action='store_true')
parser.add_argument('--application', action='store_true')
parser.add_argument('--phase1b', action='store_true')
parser.add_argument('--shadow', action='store_true')
parser.add_argument('--motion', action='store_true')
parser.add_argument('--font-size', action='store_true')
parser.add_argument('--timeline-length', action='store_true')
parser.add_argument('--html-optimization', action='store_true')
parser.add_argument('--compare-review', type=Path, action='append', default=[])
args = parser.parse_args()
if args.timeline_length:
    args.font_size = True
if args.font_size:
    args.motion = True
if args.motion:
    args.shadow = True
if args.shadow:
    args.phase1b = True
workspace = Workspace('scrolltext','e2e',manual=args.keep_for_review) if args.output is None else None
work = args.output.resolve() if args.output else workspace.path
work.mkdir(parents=True, exist_ok=True)
(work / "results.json").unlink(missing_ok=True)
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
data = Path(tempfile.mkdtemp(prefix='appdata-', dir=work))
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
        (workspace.run if workspace else subprocess.run)([str(x) for x in command], env=environment, stdout=stream,
                       stderr=subprocess.STDOUT, check=True, timeout=timeout, cwd=ROOT)

background = work / 'background.mkv'
run(['ffmpeg', '-v', 'error', '-y', '-f', 'lavfi', '-i', 'testsrc2=size=320x180:rate=25',
     '-f', 'lavfi', '-i', 'sine=frequency=440:sample_rate=48000', '-t', '4',
     '-c:v', 'ffv1', '-pix_fmt', 'bgra', '-c:a', 'pcm_s16le', '-ac', '2', background],
    'fixture.log', hostenv)
run([build / 'extensions/extension_scrolltext', bundle / 'lib/mlt-7', work], 'native.log')
if args.shadow:
    run([build / 'extensions/extension_scrolltext_shadow', bundle / 'lib/mlt-7'], 'shadow-native.log')
if args.motion:
    run([build / 'extensions/extension_scrolltext_motion', bundle / 'lib/mlt-7', work], 'motion-native.log')
project = work / 'project.mlt'
if args.application:
    # Explicitly enable the previously accepted legacy video output only in
    # these isolated settings; no productive configuration is read or written.
    (data / 'shotcut.ini').write_text('[player]\noldVideoOutput=true\ngpu=false\n', encoding='utf-8')
    appenv = dict(env, SHOTCUT_WATCHDOG='1', SCROLLTEXT_SELFTEST='1', SCROLLTEXT_SELFTEST_OUTPUT=str(work / 'shotcut.mlt'),
                  SCROLLTEXT_SELFTEST_BACKGROUND=str(background))
    if args.phase1b:
        template = work / 'import.html'
        shutil.copy2(ROOT / 'extensions/tests/scrolltext-formatted.html', template)
        appenv.update(SCROLLTEXT_SELFTEST_PHASE1B='1', SCROLLTEXT_SELFTEST_HTML=str(template))
    if args.html_optimization:
        appenv['SCROLLTEXT_SELFTEST_HTML_OPTIMIZATION'] = '1'
    if args.shadow:
        appenv['SCROLLTEXT_SELFTEST_SHADOW'] = '1'
    if args.motion:
        appenv['SCROLLTEXT_SELFTEST_MOTION'] = '1'
    if args.font_size:
        appenv['SCROLLTEXT_SELFTEST_FONT_SIZE'] = '1'
        (work / 'shotcut.mlt.size-input.html.json').unlink(missing_ok=True)
    marker = work / 'shotcut.mlt.passed'
    marker.unlink(missing_ok=True)
    run([bundle / 'bin/shotcut', '--appdata', data, '--noupgrade'], 'application.log', appenv, 90)
    assert marker.exists(), 'No fresh application success marker'
    project = work / 'shotcut.mlt'
    if args.font_size:
        assert (work / 'shotcut.mlt.size-input.html.json').is_file(), 'No fresh font size measurements'
        assert [m['points'] for m in json.loads((work / 'shotcut.mlt.size-input.html.json').read_text())] == [20, 80, 150, 20], 'Incomplete font size UI test'

    if args.shadow:
        states = [{p.get('name'): p.text for p in node.findall('property')}
                  for node in ET.parse(project).iter('producer')]
        assert any(s.get('scrolltext.shadow.enabled') == '1'
                   and float(s.get('scrolltext.shadow.offset_x', '0')) == -8
                   and float(s.get('scrolltext.shadow.opacity', '0')) == .6
                   and float(s.get('scrolltext.shadow.blur', '0')) == 4 for s in states), 'Missing tested shadow state in project'


    if args.motion:
        assert any(p.get('name') == 'scrolltext.direction' and p.text == 'left'
                   for p in ET.parse(project).iter('property')), 'Ticker state missing'
        assert any(p.get('name') == 'scrolltext.loop' and p.text == '1'
                   for p in ET.parse(project).iter('property')), 'Loop state missing'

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
font_size_export = None
if args.font_size:
    sized = work / 'font-size-150.mkv'
    run([bundle / 'bin/melt', '-silent', work / 'shotcut.mlt.size-150.mlt', '-consumer', f'avformat:{sized}',
         'vcodec=ffv1', 'pix_fmt=bgra', 'acodec=pcm_s16le', 'real_time=-1', 'threads=1'], 'font-size-150.log')
    sized_video = decode(sized)
    assert len(sized_video) == 100 * frame_bytes, 'Incomplete 150pt export'
    assert sized_video[50 * frame_bytes:51 * frame_bytes] == (work / 'shotcut.mlt.size-150.rgba').read_bytes(), '150pt preview/export differs'
    assert decode(sized, True) == decode(background, True), '150pt export changes background PCM'
    font_size_export = dict(points=150, frames=100, native_frame50_identical=True, audio_pcm_identical=True)
motion_exports = []
if args.motion:
    for case in json.loads((work / 'motion-cases.json').read_text()):
        name = case['name']
        output = work / f'{name}.mkv'
        run([bundle / 'bin/melt', '-silent', work / f'{name}.mlt', '-consumer', f'avformat:{output}',
             'vcodec=ffv1', 'pix_fmt=bgra', 'acodec=pcm_s16le', 'real_time=-1', 'threads=1'], f'{name}.log')
        rendered = decode(output)
        assert len(rendered) == case['fps'] * 4 * frame_bytes, f'Incomplete export: {name}'
        samples = b''.join(rendered[n * frame_bytes:(n + 1) * frame_bytes] for n in case['frames'])
        assert samples == (work / f'{name}.rgba').read_bytes(), f'Native preview/export differs: {name}'
        assert decode(output, True) == decode(background, True), f'Audio changed: {name}'
        motion_exports.append(dict(name=name, fps=case['fps'], frames=case['fps'] * 4,
                                   samples_identical=True, audio_pcm_identical=True))
length_results = None
if args.timeline_length:
    long_background = work / 'background120.mkv'
    run(['ffmpeg', '-v', 'error', '-y', '-f', 'lavfi', '-i', 'testsrc2=size=320x180:rate=25',
         '-f', 'lavfi', '-i', 'sine=frequency=440:sample_rate=48000', '-t', '120',
         '-c:v', 'ffv1', '-pix_fmt', 'bgra', '-c:a', 'pcm_s16le', '-ac', '2', long_background],
        'length-fixture.log', hostenv, 120)
    long_data = Path(tempfile.mkdtemp(prefix='length-appdata-', dir=work))
    (long_data / 'shotcut.ini').write_text('[player]\noldVideoOutput=true\ngpu=false\n', encoding='utf-8')
    long_project = work / 'length.mlt'
    longenv = dict(env, SHOTCUT_WATCHDOG='1', SCROLLTEXT_SELFTEST='1', SCROLLTEXT_SELFTEST_LENGTH='1',
                   SCROLLTEXT_SELFTEST_OUTPUT=str(long_project), SCROLLTEXT_SELFTEST_BACKGROUND=str(long_background),
                   XDG_CONFIG_HOME=str(long_data / 'config'), XDG_DATA_HOME=str(long_data / 'data'),
                   XDG_CACHE_HOME=str(long_data / 'cache'), XDG_STATE_HOME=str(long_data / 'state'))
    for suffix in ['.passed', '.length.json']:
        Path(str(long_project) + suffix).unlink(missing_ok=True)
    run([bundle / 'bin/shotcut', '--appdata', long_data, '--noupgrade'], 'length-application.log', longenv, 240)
    assert Path(str(long_project) + '.passed').is_file(), 'No fresh 120-second queue success'
    length_results = json.loads(Path(str(long_project) + '.length.json').read_text())
    assert length_results['real_edge_drag'] and length_results['extended_frames'] == 3000
    long_export = work / 'length.mkv'
    run([bundle / 'bin/melt', '-silent', long_project, '-consumer', f'avformat:{long_export}',
         'vcodec=ffv1', 'pix_fmt=bgra', 'acodec=pcm_s16le', 'real_time=-1', 'threads=1'], 'length-export.log', timeout=240)
    def ffoutput(path, arguments):
        return subprocess.check_output(['ffmpeg', '-v', 'error', '-i', str(path)] + arguments + ['-'], env=hostenv, timeout=180)
    def framehash(path):
        return ffoutput(path, ['-map', '0:v:0', '-pix_fmt', 'rgba', '-f', 'framemd5'])
    def pcmhash(path):
        return ffoutput(path, ['-map', '0:a:0', '-c:a', 'pcm_s16le', '-f', 'hash', '-hash', 'sha256'])
    queued = Path(str(long_project) + '.queued.mkv')
    hashes = framehash(long_export)
    assert len([line for line in hashes.splitlines() if line and not line.startswith(b'#')]) == 3000, 'Incomplete 120-second export'
    assert framehash(queued) == hashes, '120-second queue/direct video mismatch'
    assert pcmhash(queued) == pcmhash(long_export) == pcmhash(long_background), '120-second PCM changed'
    late = ffoutput(long_export, ['-vf', 'select=eq(n\\,2950)+eq(n\\,2999)', '-fps_mode', 'passthrough', '-pix_fmt', 'rgba', '-f', 'rawvideo'])
    assert late == Path(str(long_project) + '.late.rgba').read_bytes(), 'Late native preview/export mismatch'
    once = work / 'length-once-tail.mkv'
    run([bundle / 'bin/melt', '-silent', str(long_project) + '.once.mlt', 'in=2950', 'out=2999',
         '-consumer', f'avformat:{once}', 'vcodec=ffv1', 'pix_fmt=bgra', 'acodec=pcm_s16le',
         'real_time=-1', 'threads=1'], 'length-once-export.log')
    background_tail = ffoutput(long_background, ['-vf', 'select=gte(n\\,2950)', '-fps_mode', 'passthrough', '-pix_fmt', 'rgba', '-f', 'rawvideo'])
    assert decode(once) == background_tail and len(background_tail) == 50 * frame_bytes, 'Non-loop tail is not transparent over background'
    length_results.update(export_frames=3000, queue_direct_identical=True, pcm_identical=True,
                          late_frames_identical=True, non_loop_tail_frames=50)
legacy = []
for index, baseline in enumerate(args.compare_review):
    baseline = baseline.resolve()
    restored = work / f'legacy-{index}.mkv'
    run([bundle / 'bin/melt', '-silent', baseline / 'shotcut.mlt', '-consumer',
         f'avformat:{restored}', 'vcodec=ffv1', 'pix_fmt=bgra', 'acodec=pcm_s16le',
         'real_time=-1', 'threads=1'], f'legacy-{index}.log')
    assert decode(restored) == decode(baseline / 'export.mkv'), 'Legacy project video changed'
    assert decode(restored, True) == decode(baseline / 'export.mkv', True), 'Legacy project audio changed'
    legacy.append(dict(review=baseline.name, video_identical=True, audio_identical=True))
result = dict(timeline_length=length_results, font_size_export=font_size_export, motion_exports=motion_exports, legacy_reviews=legacy, phase='1C' if args.motion else '1B.1' if args.shadow else '1B' if args.phase1b else '1A', native='passed', application='passed' if args.application else 'not run',
              export_frames=100, size=[320, 180], fps='25/1', background='moving testsrc2 + sine',
              audio_pcm_identical=True, queue_matches_direct=args.application, start_background_identical=True,
              untouched_pixels_frame50=unchanged, project=project.name)
(work / 'results.json').write_text(json.dumps(result, indent=2) + '\n', encoding='utf-8')
print(json.dumps(result, indent=2))
print('Artifacts:', work)

# Keep the manual launcher tied to exactly the bundle tested above.
review = work / 'review-appdata'
review.mkdir(exist_ok=True)
if not (review / 'shotcut.ini').exists():
    (review / 'shotcut.ini').write_text('[player]\noldVideoOutput=true\ngpu=false\n', encoding='utf-8')
launcher = ['#!/bin/sh', 'set -eu', 'unset SCROLLTEXT_SELFTEST SPEEDZOOM_SELFTEST SCROLLTEXT_SELFTEST_PHASE1B SCROLLTEXT_SELFTEST_SHADOW SCROLLTEXT_SELFTEST_MOTION SCROLLTEXT_SELFTEST_FONT_SIZE SCROLLTEXT_SELFTEST_LENGTH SCROLLTEXT_SELFTEST_HTML_OPTIMIZATION SHOTCUT_WATCHDOG']
for key, value in env.items():
    if key in ('LD_LIBRARY_PATH', 'QT_PLUGIN_PATH', 'QML2_IMPORT_PATH', 'MLT_REPOSITORY',
               'MLT_DATA', 'MLT_PROFILES_PATH', 'FREI0R_PATH', 'LADSPA_PATH'):
        launcher.append(f'export {key}={shlex.quote(value)}')
for key, folder in [('XDG_CONFIG_HOME', 'config'), ('XDG_DATA_HOME', 'data'),
                    ('XDG_CACHE_HOME', 'cache'), ('XDG_STATE_HOME', 'state')]:
    launcher.append(f'export {key}={shlex.quote(str(review / folder))}')
launcher.append('exec ' + shlex.join([str(bundle / 'bin/shotcut'), '--appdata', str(review),
                                    '--noupgrade']) + ' "$@"')
(work / 'open-review.sh').write_text('\n'.join(launcher) + '\n', encoding='utf-8')
def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()
sources = ['src/mainwindow.cpp', 'src/main.cpp', 'src/openotherdialog.cpp', 'src/models/audiolevelstask.cpp',
           'extensions/CMakeLists.txt', 'extensions/mlt/factory.c']
sources += [str(path.relative_to(ROOT)) for folder in ['extensions/mlt/scrolltext',
            'extensions/scrolltext'] for path in sorted((ROOT / folder).glob('*')) if path.is_file()]
sources += ['extensions/tests/' + name for name in ['scrolltext.cpp', 'scrolltext_selftest.cpp',
                                                  'scrolltext_e2e.py', 'scrolltext-formatted.html', 'scrolltext_shadow.cpp', 'scrolltext_motion.cpp']]
manifest = dict(base_commit=subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=ROOT, text=True).strip(),
                branch=subprocess.check_output(['git', 'branch', '--show-current'], cwd=ROOT, text=True).strip(), working_tree=True, qt='6.10.3', mlt='7.41.0',
                kind='isolated SDK review tree, not AppImage',
                sources={name: sha(ROOT / name) for name in sources},
                binaries={name: sha(bundle / name) for name in ['bin/shotcut', 'lib/mlt-7/libmltnanotank.so']},
                launcher_sha256=sha(work / 'open-review.sh'))
assert sha(build / 'src/shotcut') == manifest['binaries']['bin/shotcut']
(work / 'build-manifest.json').write_text(json.dumps(manifest, indent=2) + '\n', encoding='utf-8')

if workspace:
    workspace.success()
    print('Cleanup reports:',workspace.report_path)
