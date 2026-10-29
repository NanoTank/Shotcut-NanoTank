#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Compare existing legacy/new video outputs without modifying either implementation."""
import argparse
import json
import os
from pathlib import Path
import subprocess
from workspace import Workspace
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--bundle',type=Path,required=True)
p.add_argument('--project',type=Path,required=True)
p.add_argument('--desktop',action='store_true')
p.add_argument('--keep-for-review',action='store_true')
a=p.parse_args();bundle=a.bundle.resolve()
w=Workspace('integration','video-output',manual=a.keep_for_review)
reports=[]
for legacy in (False,True):
    work=w.path/('legacy' if legacy else 'new');work.mkdir()
    app=work/'appdata';app.mkdir()
    (app/'shotcut.ini').write_text('[player]\nprofile=atsc_1080p_25\noldVideoOutput='+str(legacy).lower()+'\n')
    env=dict(os.environ,QT_QPA_PLATFORM='xcb' if a.desktop else 'offscreen',SDL_AUDIODRIVER='dummy',
             NANOTANK_INTEGRATION_SELFTEST='1',NANOTANK_INTEGRATION_WORK=str(work),
             NANOTANK_PLAYBACK_PROJECT=str(a.project.resolve()),
             LD_LIBRARY_PATH=str(bundle/'lib'),MLT_REPOSITORY=str(bundle/'lib/mlt-7'),
             MLT_DATA=str(bundle/'share/mlt-7'),MLT_PROFILES_PATH=str(bundle/'share/mlt-7/profiles'),
             QT_PLUGIN_PATH=str(bundle/'lib/qt6'),QML2_IMPORT_PATH=str(bundle/'lib/qml'),
             XDG_CONFIG_HOME=str(work/'config'),XDG_DATA_HOME=str(work/'data'),XDG_CACHE_HOME=str(work/'cache'))
    for name in ('QT_QUICK_BACKEND','QSG_RHI_BACKEND','RIFE_SELFTEST','SPEEDZOOM_SELFTEST','SCROLLTEXT_SELFTEST'):
        env.pop(name,None)
    if not a.desktop:env['QT_QUICK_BACKEND']='software'
    with (work/'application.log').open('wb') as log:
        w.run([str(bundle/'bin/shotcut'),'--appdata',str(app),'--noupgrade'],env=env,
              stdout=log,stderr=log,timeout=45,check=True)
    r=json.loads((work/'playback.json').read_text());r['desktop']=a.desktop
    if (work/'video.png').is_file():
        raw=w.run(['ffmpeg','-v','error','-i',str(work/'video.png'),'-vf','crop=iw/2:ih/2,scale=32:18',
                   '-pix_fmt','rgb24','-f','rawvideo','-'],capture_output=True,check=True).stdout
        r['framebuffer_distinct_colors']=len({raw[i:i+3] for i in range(0,len(raw),3)})
    else:r['framebuffer_distinct_colors']=0
    reports.append(r)
assert reports[1]['position']>120 and reports[1]['displayed_frames']>0
(w.path/'video-output.json').write_text(json.dumps(reports,indent=2)+'\n')
w.success();print(json.dumps(dict(work=str(w.path),reports=str(w.report_path),outputs=reports),indent=2))
