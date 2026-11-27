#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Real Qt FrameRepair tab with isolated settings and no project mutation."""
import argparse
import json
import hashlib
import os
from pathlib import Path
import shutil
from workspace import Workspace
ROOT=Path(__file__).resolve().parents[2]
p=argparse.ArgumentParser(description=__doc__);p.add_argument('--source',type=Path,required=True);p.add_argument('--profile',default='atsc_1080p_25');p.add_argument('--image',type=Path);p.add_argument('--python-runtime',type=Path);p.add_argument('--adaptive',choices=['repair','diagnosis']);p.add_argument('--phase2b',action='store_true');p.add_argument('--phase2c',choices=['cfr','vfr','clean']);p.add_argument('--keep-for-review',action='store_true');a=p.parse_args()
w=Workspace('framerepair','gui',manual=a.keep_for_review);work=w.path
if a.image:
    with (work/'extract.log').open('wb') as log:w.run([str(a.image.resolve()),'--appimage-extract'],cwd=work,stdout=log,stderr=log,timeout=90,check=True)
    bundle=work/'squashfs-root/usr/bin';repository=bundle/'lib/mlt-7'
else:
    runtime=ROOT/'.local-sdk/runtime/Shotcut.app';bundle=work/'app';(bundle/'bin').mkdir(parents=True);(bundle/'lib').symlink_to(runtime/'lib');(bundle/'share').symlink_to(runtime/'share')
    shutil.copy2(ROOT/'build/integration-sdk/src/shotcut',bundle/'bin/shotcut')
    shutil.copy2(ROOT/'build/integration-sdk/extensions/nanotank-cleanup-verify',bundle/'bin/nanotank-cleanup-verify')
    if a.python_runtime: (bundle/'frame-repair-python').symlink_to(a.python_runtime.resolve())
    for tool in ('ffmpeg','ffprobe'): (bundle/'bin'/tool).symlink_to(runtime/'bin'/tool)
    repository=work/'repository';repository.mkdir()
    for entry in (runtime/'lib/mlt-7').iterdir():(repository/entry.name).symlink_to(entry)
    for name,target in {'libmltnanotank.so':ROOT/'build/integration-sdk/extensions/libmltnanotank.so','libmltcore.so':ROOT/'build/mlt-timeremap/cbe85141c7be28ca/libmltcore.so'}.items():
        (repository/name).unlink(missing_ok=True);(repository/name).symlink_to(target)
appdata=work/'appdata';appdata.mkdir();(appdata/'shotcut.ini').write_text('language=de\n[player]\nprofile='+a.profile+'\noldVideoOutput=true\n')
env=dict(os.environ,SHOTCUT_WATCHDOG='1',QT_QPA_PLATFORM='offscreen',QT_QUICK_BACKEND='software',SDL_AUDIODRIVER='dummy',
         NANOTANK_INTEGRATION_SELFTEST='1',NANOTANK_FRAMEREPAIR_SELFTEST='1',NANOTANK_INTEGRATION_SOURCE=str(a.source.resolve()),NANOTANK_INTEGRATION_WORK=str(work),
         XDG_CONFIG_HOME=str(work/'config'),XDG_DATA_HOME=str(work/'data'),XDG_CACHE_HOME=str(work/'cache'),
         LD_LIBRARY_PATH=str(bundle/'lib'),MLT_REPOSITORY=str(repository),MLT_DATA=str(bundle/'share/mlt-7'),MLT_PROFILES_PATH=str(bundle/'share/mlt-7/profiles'),QT_PLUGIN_PATH=str(bundle/'lib/qt6'),QML2_IMPORT_PATH=str(bundle/'lib/qml'))
if a.adaptive:env['NANOTANK_FRAMEREPAIR_ADAPTIVE']=a.adaptive
if a.phase2c:env['NANOTANK_FRAMEREPAIR_PHASE2C']=a.phase2c
if a.phase2b:env['NANOTANK_FRAMEREPAIR_PHASE2B']='1'
with (work/'application.log').open('wb') as log:w.run([str(bundle/'bin/shotcut'),'--appdata',str(appdata),'--noupgrade'],env=env,stdout=log,stderr=log,timeout=180,check=True)
report=json.loads((work/'frame-gui.json').read_text());assert report['worker_sha256']==hashlib.sha256((ROOT/'extensions/cleanup/framerepair_worker.py').read_bytes()).hexdigest();assert (work/'framerepair_vfr.py').read_bytes()==(ROOT/'extensions/cleanup/framerepair_vfr.py').read_bytes();w.success();print(json.dumps(dict(work=str(work),reports=str(w.report_path),**report)))
