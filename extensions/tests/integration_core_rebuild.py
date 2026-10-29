#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Fresh pinned MLT rebuild and negative guards; run inside the qualified SDK."""
import json
import os
from pathlib import Path
import shutil
import sys
from workspace import Workspace
ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/'extensions/build'))
from mlt_overlay import build,default_directory,sha,verified,verified_install

w=Workspace('integration','core-rebuild')
target=w.path/'core'
build(target)
rebuilt=verified(target);cached=verified(default_directory())
assert rebuilt['inputs']==cached['inputs']
runtime=ROOT/'.local-sdk/runtime/Shotcut.app'
repository=w.path/'repository';repository.mkdir()
for source in (runtime/'lib/mlt-7').glob('*.so'):(repository/source.name).symlink_to(source)
(repository/'libmltcore.so').unlink();(repository/'libmltcore.so').symlink_to(target/'libmltcore.so')
probe=w.path/'probe'
source=ROOT/'.local-sdk/sources/mlt-0926a754fcb85b0a1a61a89c56e2a03ff3ea8270/src'
w.run(['cc','-std=gnu11','-O2','-I'+str(source),'-I'+str(ROOT/'.local-sdk/mlt-config/src/framework'),
       str(ROOT/'extensions/tests/rife_time_probe.c'),'-L'+str(runtime/'lib'),'-lmlt-7','-lm','-o',str(probe)],check=True)
env=dict(os.environ,LD_LIBRARY_PATH=str(runtime/'lib'),MLT_REPOSITORY=str(repository),MLT_DATA=str(runtime/'share/mlt-7'),MLT_PROFILES_PATH=str(runtime/'share/mlt-7/profiles'))
r=w.run([str(probe),'200/1','25/1','8','20','25','100','0'],env=env,check=True,capture_output=True,timeout=60)
rows={int(v.split(',')[0]):int(v.split(',')[-1]) for v in r.stdout.decode().splitlines() if not v.startswith('#')}
assert len(rows)==643 and [rows[134],rows[135]]==[204,205]
bad=w.path/'bad-install';(bad/'lib/mlt-7').mkdir(parents=True)
(bad/'nanotank-mlt.json').write_text(json.dumps(cached))
shutil.copy2(runtime/'lib/mlt-7/libmltcore.so',bad/'lib/mlt-7/libmltcore.so')
try:verified_install(bad)
except RuntimeError:old_rejected=True
else:raise AssertionError('old core accepted')
shutil.copy2(default_directory()/'libmltcore.so',bad/'lib/mlt-7/libmltcore.so')
changed=dict(cached);changed['inputs']=dict(cached['inputs'],patch_sha256='0'*64)
(bad/'nanotank-mlt.json').write_text(json.dumps(changed))
try:verified_install(bad)
except RuntimeError:wrong_patch_rejected=True
else:raise AssertionError('wrong patch accepted')
(w.path/'rebuild.json').write_text(json.dumps(dict(rebuilt=rebuilt,cached=cached,bit_identical=rebuilt['module_sha256']==cached['module_sha256'],known_pair=[204,205],old_core_rejected=old_rejected,wrong_patch_rejected=wrong_patch_rejected),indent=2)+'\n')
w.success();print(w.report_path)
