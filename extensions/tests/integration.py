#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Shared Qt project with SpeedZoom, ScrollText and actual RIFE; full export/audio audit."""
import argparse
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
from workspace import Workspace

root = Path(__file__).resolve().parents[2]
p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--bundle', type=Path, required=True)
p.add_argument('--gui-only',action='store_true',help='Check packaged Qt project without repeating full exports')
p.add_argument('--fixture-from',type=Path,help='Reuse an existing synthetic fixture and immutable RIFE results')
p.add_argument('--keep-for-review', action='store_true')
p.add_argument('--acceptance', action='store_true', help='Current blend/HTML features and cross-extension undo')
a = p.parse_args()
bundle = a.bundle.resolve()
w = Workspace('integration', 'combined', manual=a.keep_for_review)
work = w.path
source = work/'source.mkv'
if a.fixture_from:
    shutil.copy2(a.fixture_from/'source.mkv',source)
    shutil.copytree(a.fixture_from/'results',work/'results')
else:
    w.run(['ffmpeg','-v','error','-n','-f','lavfi','-i',
           'testsrc2=size=320x180:rate=30:duration=5','-f','lavfi','-i',
           'sine=frequency=700:sample_rate=48000:duration=5',
           '-c:v','libx264','-pix_fmt','yuv420p','-c:a','pcm_s16le','-ac','2',str(source)],check=True)
appdata = work/'appdata';appdata.mkdir()
(appdata/'shotcut.ini').write_text('[player]\nprofile=atsc_1080p_25\noldVideoOutput=true\n')
if a.acceptance:
    (appdata/'shotcut.ini').write_text('language=de\n[player]\nprofile=atsc_1080p_25\noldVideoOutput=true\n')
    (work/'credits.html').write_text("<body style='font-family:DejaVu Sans;font-size:24px;color:white'><h1 align='center'>NanoTank Integration</h1><p align='center' style='letter-spacing:3px'>SpeedZoom – RIFE – ScrollText</p><p align='center'><mark>8× RIFE</mark> <del>Alt</del> <ins>Neu</ins></p><p align='center' style='color:#ff8000'><i>Grüße Ω &amp; Unicode</i></p></body>")
env = dict(os.environ, QT_QPA_PLATFORM='offscreen', QT_QUICK_BACKEND='software',
           SDL_AUDIODRIVER='dummy', NANOTANK_INTEGRATION_SELFTEST='1',
           NANOTANK_INTEGRATION_WORK=str(work), NANOTANK_INTEGRATION_SOURCE=str(source),
           XDG_CONFIG_HOME=str(work/'config'), XDG_DATA_HOME=str(work/'data'), XDG_CACHE_HOME=str(work/'cache'),
           LD_LIBRARY_PATH=str(bundle/'lib'), MLT_REPOSITORY=str(bundle/'lib/mlt-7'),
           MLT_DATA=str(bundle/'share/mlt-7'),MLT_PROFILES_PATH=str(bundle/'share/mlt-7/profiles'),
           QT_PLUGIN_PATH=str(bundle/'lib/qt6'),QML2_IMPORT_PATH=str(bundle/'lib/qml'),
           FREI0R_PATH=str(bundle/'lib/frei0r-1'),LADSPA_PATH=str(bundle/'lib/ladspa'))
for name in ('RIFE_SELFTEST','SPEEDZOOM_SELFTEST','SCROLLTEXT_SELFTEST'):
    env.pop(name,None)
if a.acceptance:env['NANOTANK_INTEGRATION_ACCEPTANCE']='1'
with (work/'application.log').open('wb') as log:
    w.run([str(bundle/'bin/shotcut'),'--appdata',str(appdata),'--noupgrade'],env=env,
          stdin=subprocess.DEVNULL,stdout=log,stderr=log,check=True,timeout=300)
report = json.loads((work/'combined.json').read_text())
render_env = dict(env);render_env.pop('NANOTANK_INTEGRATION_SELFTEST')
sys.path.insert(0,str(root/'extensions/prototypes/rife'))
from ffv1 import progressive_ffv1
from rife_ramp_oracle import audio_timing
report['mlt_exports_checked']=not a.gui_only
if not a.gui_only:
    hashes=[]
    images=[]
    for name in ('combined','without-text'):
        raw=work/f'{name}-raw.mkv';output=work/f'{name}.mkv'
        with (work/f'{name}-export.log').open('wb') as log:
            w.run([str(bundle/'bin/melt'),str(work/f'{name}.mlt'),'-consumer',f'avformat:{raw}',
                   'vcodec=ffv1','acodec=pcm_s24le','pix_fmt=yuv422p','progressive=1',
                   'real_time=-1','threads=1'],env=render_env,stdout=log,stderr=log,check=True,timeout=300)
        info=progressive_ffv1(raw,output)
        video=[f for f in info['frames'] if f['media_type']=='video']
        assert len(video)==report['frames'] and all(f['interlaced_frame']==0 for f in video)
        report[name+'_audio']=audio_timing(info,report['frames']/25)
        data=w.run(['ffmpeg','-v','error','-i',str(output),'-map','0:a:0','-f','hash','-hash','sha256','-'],
                   capture_output=True,check=True).stdout.decode().strip()
        hashes.append(data)
        video_hash=w.run(['ffmpeg','-v','error','-i',str(output),'-map','0:v:0',
                          '-map','0:v:0','-f','framehash','-hash','sha256','-'],capture_output=True,check=True).stdout
        images.append([line.split(b',')[-1].strip() for line in video_hash.splitlines() if not line.startswith(b'#')])
        raw.unlink() # Fully verified progressive delivery retained for review.
    assert hashes[0]==hashes[1], 'ScrollText must preserve complete audio'
    assert images[0]!=images[1], 'ScrollText must visibly affect the shared export'
    report['text_visible_in_export']=True
    report['audio_unchanged_by_text']=True
report['interpolation']=json.loads(Path(report['result']).with_suffix('.json').read_text())['report']
(work/'combined.json').write_text(json.dumps(report,indent=2)+'\n')
w.success()
print(json.dumps(dict(work=str(work),reports=str(w.report_path),**report),indent=2))
