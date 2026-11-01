#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Start the isolated Cleanup review; never use productive Shotcut settings."""
import argparse
import hashlib
import os
from pathlib import Path
import sys
sys.path.insert(0, str(Path(__file__).resolve().parents[1]/'tests'))
from workspace import Workspace
ROOT = Path(__file__).resolve().parents[2]
p = argparse.ArgumentParser(description=__doc__)
p.add_argument('project', nargs='?', type=Path)
phases=p.add_mutually_exclusive_group()
phases.add_argument('--phase2c',action='store_true',help='Use the simplified automatic cleanup review package')
phases.add_argument('--phase2b',action='store_true',help='Use the separate Phase 2B inspector review package')
phases.add_argument('--phase2a',action='store_true',help='Use the separate FrameRepair review package')
a = p.parse_args()
out = ROOT/('out/cleanup-phase2c' if a.phase2c else 'out/cleanup-phase2b' if a.phase2b else 'out/cleanup-phase2a' if a.phase2a else 'out/cleanup-phase1')
name = (out/'APPIMAGE').read_text().strip()
if Path(name).name != name or not name.endswith('.AppImage'):
    raise RuntimeError('Invalid review image marker')
image = out/name
expected = image.with_suffix('.AppImage.sha256').read_text().split()[0]
if hashlib.sha256(image.read_bytes()).hexdigest() != expected:
    raise RuntimeError('Review image checksum mismatch')
w = Workspace('cleanup-media', 'manual-review', manual=True)
appdata = w.path/'appdata'; appdata.mkdir()
(appdata/'shotcut.ini').write_text('language=de\n[player]\nprofile=atsc_1080p_25\noldVideoOutput=true\n')
env = dict(os.environ)
for key in list(env):
    if key in ('LD_LIBRARY_PATH','LD_PRELOAD','QT_PLUGIN_PATH','QML2_IMPORT_PATH','QML_IMPORT_PATH','APPDIR') or key.startswith(('NANOTANK_','RIFE_SELFTEST','SCROLLTEXT_SELFTEST','SPEEDZOOM_SELFTEST')):
        env.pop(key, None)
with (w.path/'extract.log').open('wb') as log:
    w.run([str(image),'--appimage-extract'],cwd=w.path,env=env,stdout=log,stderr=log,check=True,timeout=90)
env['SHOTCUT_NANOTANK_APPDATA'] = str(appdata)
project = a.project
if project is None and (out/'REVIEW_WORK').is_file():
    candidate = Path((out/'REVIEW_WORK').read_text().strip())/('framerepair-review.mlt' if a.phase2a or a.phase2b or a.phase2c else '25-4-3/corrected.mlt')
    if candidate.is_file(): project = candidate
command = [str(w.path/'squashfs-root/AppRun')]
if project: command.append(str(project.resolve()))
print('Isolierter manueller Prüfstand:', w.path, flush=True)
with (w.path/'application.log').open('wb') as log:
    w.run(command,env=env,stdout=log,stderr=log,check=True)
w.success()
