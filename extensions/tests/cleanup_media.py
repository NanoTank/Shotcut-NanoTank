#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Original-media fixtures and real Qt AspectRepair in an isolated central workspace."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import struct
import re
from workspace import Workspace

ROOT = Path(__file__).resolve().parents[2]
p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--keep-for-review', action='store_true')
p.add_argument('--image', type=Path, help='Test the actual extracted review AppImage')
a = p.parse_args()
w = Workspace('cleanup-media', 'phase1', manual=a.keep_for_review)
work = w.path
if a.image:
    with (work/'extract.log').open('wb') as log:
        w.run([str(a.image.resolve()), '--appimage-extract'], cwd=work, stdout=log, stderr=log, check=True, timeout=90)
    runtime = work/'squashfs-root/usr/bin'
    bundle = runtime
    repository = runtime/'lib/mlt-7'
else:
    runtime = ROOT/'.local-sdk/runtime/Shotcut.app'
    work = w.path
    bundle = work/'app'
    (bundle/'bin').mkdir(parents=True)
    (bundle/'share').mkdir()
    for entry in (runtime/'share').iterdir():
        (bundle/'share'/entry.name).symlink_to(entry)
    for tool in ('ffprobe', 'ffmpeg', 'melt'):
        (bundle/'bin'/tool).symlink_to(runtime/'bin'/tool)
    shutil.copy2(ROOT/'build/integration-sdk/src/shotcut', bundle/'bin/shotcut')
    (bundle/'lib').symlink_to(runtime/'lib')
    repository = work/'repository'; repository.mkdir()
    for entry in (runtime/'lib/mlt-7').iterdir():
        (repository/entry.name).symlink_to(entry)
    for name, target in {'libmltnanotank.so': ROOT/'build/integration-sdk/extensions/libmltnanotank.so',
                         'libmltcore.so': ROOT/'build/mlt-timeremap/cbe85141c7be28ca/libmltcore.so'}.items():
        path = repository/name
        if path.is_symlink(): path.unlink()
        path.symlink_to(target)
env = dict(os.environ, SHOTCUT_WATCHDOG='1', QT_QPA_PLATFORM='offscreen', QT_QUICK_BACKEND='software', SDL_AUDIODRIVER='dummy',
           LD_LIBRARY_PATH=str(runtime/'lib'), MLT_REPOSITORY=str(repository),
           MLT_DATA=str(runtime/'share/mlt-7'), MLT_PROFILES_PATH=str(runtime/'share/mlt-7/profiles'),
           QT_PLUGIN_PATH=str(runtime/'lib/qt6'), QML2_IMPORT_PATH=str(runtime/'lib/qml'),
           XDG_CONFIG_HOME=str(work/'config'), XDG_DATA_HOME=str(work/'data'), XDG_CACHE_HOME=str(work/'cache'))
reports = []
pair_hashes = {}
def run(args, **kw):
    return w.run([str(x) for x in args], check=True, timeout=90, **kw)
def probe(path):
    return json.loads(run([runtime/'bin/ffprobe','-v','error','-show_streams','-show_format','-of','json',path],env=env,capture_output=True).stdout)
for fps in (25,30,50,60):
    for dar, sar in (('4-3','16/15'), ('16-9','64/45')):
        case = work/f'{fps}-{dar}'; case.mkdir()
        source = case/'source.mkv'
        run(['ffmpeg','-v','error','-n','-f','lavfi','-i',f'testsrc2=s=720x576:r={fps}:d=1',
             '-f','lavfi','-i','sine=frequency=700:sample_rate=48000:duration=1',
             '-vf',f'setsar={sar}','-c:v','ffv1','-c:a','pcm_s16le',source])
        digest = hashlib.sha256(source.read_bytes()).hexdigest()
        appdata = case/'appdata'; appdata.mkdir()
        (appdata/'shotcut.ini').write_text('language=de\n[player]\nprofile=atsc_1080p_25\noldVideoOutput=true\n')
        testenv = dict(env, NANOTANK_INTEGRATION_SELFTEST='1',NANOTANK_CLEANUP_SELFTEST='1',
                       NANOTANK_INTEGRATION_WORK=str(case),NANOTANK_INTEGRATION_SOURCE=str(source))
        with (case/'application.log').open('wb') as log:
            run([bundle/'bin/shotcut','--appdata',appdata,'--noupgrade'],env=testenv,stdout=log,stderr=log)
        report = json.loads((case/'cleanup.json').read_text())
        assert report['timestamps']['frames'] == fps, report
        assert report['timestamps']['non_monotonic'] == 0
        assert not report['timestamps']['variable_spacing_indication'], 'Container time-base quantization is not a VFR indication'
        output = case/'export.mkv'
        with (case/'export.log').open('wb') as log:
            run([runtime/'bin/melt','-silent',case/'corrected.mlt','-consumer',f'avformat:{output}',
                 'vcodec=ffv1','acodec=pcm_s16le','real_time=-1','threads=1'],env=env,stdout=log,stderr=log)
        exported = probe(output)
        assert any(s['codec_type']=='video' and s['display_aspect_ratio']=='16:9' for s in exported['streams']), exported
        assert any(s['codec_type']=='audio' for s in exported['streams']), exported
        video_hash = run([runtime/'bin/ffmpeg','-v','error','-i',output,'-map','0:v:0','-f','hash','-hash','sha256','-'],env=env,capture_output=True).stdout.decode().strip()
        audio_hash = run([runtime/'bin/ffmpeg','-v','error','-i',output,'-map','0:a:0','-f','hash','-hash','sha256','-'],env=env,capture_output=True).stdout.decode().strip()
        if fps in pair_hashes:
            assert pair_hashes[fps] == (video_hash, audio_hash), 'Corrected 4:3/16:9 sources must render identical images and audio'
        pair_hashes[fps] = (video_hash, audio_hash)
        assert hashlib.sha256(source.read_bytes()).hexdigest() == digest
        reports.append(dict(fps=fps,dar=dar,original_sha256=digest,export=exported,video_hash=video_hash,audio_hash=audio_hash,qt=True))
# Deliberately conflicting H.264 VUI/container: qualified as a diagnosis fixture only.
conflict = work/'conflict.mp4'
run(['ffmpeg','-v','error','-f','lavfi','-i','testsrc2=s=720x576:r=25:d=1','-vf','setsar=16/15',
     '-c:v','libx264','-threads','1','-aspect','16:9','-bsf:v','h264_metadata=sample_aspect_ratio=16/15',conflict])
data = conflict.read_bytes(); pasp = data.index(b'pasp')
assert struct.unpack('>II', data[pasp+4:pasp+12]) == (64,45)
trace = run([runtime/'bin/ffmpeg','-v','verbose','-i',conflict,'-map','0:v:0','-frames:v','1','-c:v','copy',
             '-bsf:v','trace_headers','-f','null','-'],env=env,capture_output=True).stderr.decode()
assert re.search(r'sar_width[^\n]*= 16', trace) and re.search(r'sar_height[^\n]*= 15', trace)
(work/'conflict-headers.log').write_text('\n'.join(line for line in trace.splitlines() if any(k in line for k in ('aspect_ratio_idc','sar_width','sar_height'))))
case = work/'conflict-qt'; case.mkdir(); appdata = case/'appdata'; appdata.mkdir()
(appdata/'shotcut.ini').write_text('language=de\n[player]\nprofile=atsc_1080p_25\noldVideoOutput=true\n')
with (case/'application.log').open('wb') as log:
    run([bundle/'bin/shotcut','--appdata',appdata,'--noupgrade'],env=dict(env,NANOTANK_INTEGRATION_SELFTEST='1',
        NANOTANK_CLEANUP_SELFTEST='1',NANOTANK_INTEGRATION_WORK=str(case),NANOTANK_INTEGRATION_SOURCE=str(conflict)),stdout=log,stderr=log)
conflict_report = json.loads((case/'cleanup.json').read_text())
assert '16:15' in conflict_report['bitstream_aspect']['sar']
assert any('Widerspruch:' in message for message in conflict_report['findings_de'])
info = probe(conflict)
(work/'conflict.json').write_text(json.dumps(info,indent=2))
# FrameRepair future corpus: exact repeats, changing cadence, still, near repeats and VFR.
for name, filters in {
    'exact-25-to-50':'fps=50',
    'cadence-25-to-30':'fps=30',
    'variable-cadence':'setpts=if(lt(N\\,12)\\,N\\,12+(N-12)*2)/(25*TB)',
    'near-repeat':'select=eq(n\\,0),loop=24:1:0,setpts=N/(25*TB),noise=alls=2:allf=t',
    'still':'select=eq(n\\,0),loop=24:1:0,setpts=N/(25*TB)',
    'scene-cut':'negate=enable=gte(n\\,12)',
}.items():
    run(['ffmpeg','-v','error','-f','lavfi','-i','testsrc2=s=160x90:r=25:d=1','-vf',filters,
         '-fps_mode','vfr','-c:v','ffv1',work/f'frames-{name}.mkv'])
(work/'results.json').write_text(json.dumps(dict(cases=reports,frame_repair='fixtures only; no deletion',conflict='container and VUI separately require validation'),indent=2))
w.success()
print(json.dumps(dict(work=str(work),reports=str(w.report_path),cases=len(reports))))
