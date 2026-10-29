#!/usr/bin/python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Build a project-local union repository; never copy into host MLT directories."""
import argparse
from pathlib import Path
import subprocess
root = Path(__file__).resolve().parents[2]
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('build',type=Path,nargs='?',default=root/'build/local')
p.add_argument('--mlt-overlay',type=Path)
args=p.parse_args()
build = args.build.resolve()
lib = Path(subprocess.check_output(['pkg-config','--variable=libdir','mlt-framework-7'],text=True).strip())
overlay_core=None
if args.mlt_overlay:
    from mlt_overlay import verified
    verified(args.mlt_overlay)
    overlay_core=(args.mlt_overlay/'libmltcore.so').resolve()
repo = build/'extensions/repository'
repo.mkdir(parents=True,exist_ok=True)
module = build/'extensions/libmltnanotank.so'
for source in list((lib/'mlt-7').glob('*.so'))+[module]:
    if source.name=='libmltnanotank.so' and source!=module: continue
    if source.name=='libmltcore.so' and overlay_core:
        source=overlay_core
    target = repo/source.name
    if target.is_symlink() and target.resolve()==source.resolve():continue
    if target.exists() or target.is_symlink():
        if overlay_core and source==overlay_core and target.is_symlink() and target.resolve()==(lib/'mlt-7/libmltcore.so').resolve():
            target.unlink()
        else:
            raise RuntimeError(f'Unexpected file: {target}')
    target.symlink_to(source)
print(repo)
