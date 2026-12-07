#!/usr/bin/python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Assemble the upstream AppDir layout, overlay this fork and pack with appimagetool."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
from appimage_inputs import asset_path
from cadence_runtime import install_cadence
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tests'))
from workspace import Workspace
from mlt_overlay import verified_install
root=Path(__file__).resolve().parents[2]
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--appdir',type=Path,help='Explicit fresh packaging directory; otherwise use central automatic cleanup')
parser.add_argument('--keep-for-review',action='store_true',help='Retain the registered packaging workspace explicitly')
parser.add_argument('--install',type=Path,default=root/'build/integration-install')
parser.add_argument('--replace', action='store_true', help='Replace this revision’s output after successful packaging')
parser.add_argument('--output-dir',type=Path,default=root/'out')
args=parser.parse_args()
mlt_overlay=verified_install(args.install.resolve())
subprocess.run(['python3',str(root/'extensions/build/prepare-appimage.py')],check=True)
commit=subprocess.check_output(['git','rev-parse','HEAD'],cwd=root,text=True).strip()
dirty=bool(subprocess.check_output(['git','status','--porcelain'],cwd=root,text=True))
# Distinguish review packages built from the same uncommitted HEAD. Hash source
# bytes, never owner identity or Git author/profile data. Ignored outputs excluded.
source_hash=hashlib.sha256()
paths=subprocess.check_output(['git','ls-files','--cached','--others','--exclude-standard','-z'],cwd=root).split(b'\0')
for relative in sorted(set(paths)):
    if not relative or relative.endswith(b'.md'): continue
    path=root/os.fsdecode(relative)
    if path.is_file():
        source_hash.update(relative+b'\0');source_hash.update(path.read_bytes());source_hash.update(b'\0')
source_sha=source_hash.hexdigest()
out=args.output_dir.resolve();out.mkdir(parents=True,exist_ok=True)
review_tag=f'{commit[:8]}-wip-{source_sha[:8]}' if dirty else commit[:8]
output=out/f'Shotcut-NanoTank-{review_tag}-x86_64.AppImage'
if output.exists() and not args.replace:raise RuntimeError('Review AppImage already exists; it will not be overwritten')
workspace=Workspace('packaging','appimage',manual=args.keep_for_review) if args.appdir is None else None
appdir=args.appdir.resolve() if args.appdir else workspace.path/'Shotcut.AppDir'
run=workspace.run if workspace else subprocess.run
bundle=appdir/'usr/bin'
if appdir.exists() and any(appdir.iterdir()):
    raise RuntimeError('Packaging needs a fresh empty directory; existing artifacts are never erased')
bundle.mkdir(parents=True,exist_ok=True)
# Same layout as packaging/linux/appimage/appimage.yml and the official portable archive.
shutil.copytree(root/'.local-sdk/runtime/Shotcut.app',bundle,dirs_exist_ok=True,symlinks=True)
qml=bundle/'share/shotcut/qml'
if qml.exists():shutil.rmtree(qml)  # Generated AppDir only: remove obsolete upstream QML.
shutil.copytree(args.install.resolve(),bundle,dirs_exist_ok=True,symlinks=True)
if not (bundle/'lib/mlt-7/libmltnanotank.so').is_file():
    raise RuntimeError('Native extensions module missing from package')
for program in ('ffmpeg', 'ffprobe'):
    if not os.access(bundle / 'bin' / program, os.X_OK):
        raise RuntimeError(f'{program} missing from the pinned portable runtime')
install_cadence(bundle)
for name in ['shotcut.png','org.nanotank.Shotcut.png']:
    shutil.copyfile(root/'icons/shotcut-logo-64.png',appdir/name)
shutil.copyfile(root/'icons/shotcut-logo-64.svg',appdir/'org.nanotank.Shotcut.svg')
shutil.copyfile(root/'extensions/build/AppRun',appdir/'AppRun')
(appdir/'AppRun').chmod(0o755)
desktop=(root/'packaging/linux/org.shotcut.Shotcut.desktop').read_text()
desktop=desktop.replace('Name=Shotcut','Name=Shotcut NanoTank').replace('Icon=org.shotcut.Shotcut','Icon=org.nanotank.Shotcut')
(appdir/'org.nanotank.Shotcut.desktop').write_text(desktop)
manifest={'repository':'NanoTank/Shotcut-NanoTank','commit':commit,'dirty':dirty,'source_sha256':source_sha,
          'mlt_overlay':mlt_overlay,
          'dependencies':json.loads((root/'extensions/build/appimage.lock.json').read_text()),
          'runtime_sources':(bundle/'versions').read_text().splitlines()}
(bundle/'nanotank-build.json').write_text(json.dumps(manifest,indent=2)+'\n')
# Keep the runtime's original provenance, and add the actual fork source revision.
with (bundle/'versions').open('a') as f:f.write(f'NanoTank/Shotcut-NanoTank {commit} dirty={dirty}\n')
lock=json.loads((root/'extensions/build/appimage.lock.json').read_text())
tool_asset=next(asset for asset in lock['assets'] if asset['file']==lock['appimagetool_asset'])
# Never reuse an extraction from a different, previously verified tool image.
toolroot=root/'.local-sdk/appimagetool'/tool_asset['sha256']
tool=toolroot/'squashfs-root/AppRun'
if not tool.exists():
    toolroot.mkdir(parents=True,exist_ok=True)
    image=asset_path(lock['appimagetool_asset']);image.chmod(0o755)
    with tempfile.TemporaryDirectory(dir=toolroot) as staging:
        run([str(image), '--appimage-extract'], cwd=staging, check=True, stdout=subprocess.DEVNULL)
        (Path(staging) / 'squashfs-root').rename(tool.parent)
env=dict(os.environ,ARCH='x86_64',SOURCE_DATE_EPOCH=subprocess.check_output(
    ['git','show','-s','--format=%ct','HEAD'],cwd=root,text=True).strip())
with tempfile.TemporaryDirectory(dir=out) as staging:
    staged_image = Path(staging) / output.name
    run([str(tool), '-n', '--runtime-file', str(asset_path(lock['appimage_runtime_asset'])),
         '--mksquashfs-opt', '-processors', '--mksquashfs-opt', '4', str(appdir), str(staged_image)], check=True, env=env)
    with staged_image.open('rb') as image:
        sha = hashlib.file_digest(image, 'sha256').hexdigest()
    checksum = staged_image.with_suffix('.AppImage.sha256')
    checksum.write_text(f'{sha}  {output.name}\n')
    manifest_path = Path(staging) / 'nanotank-build.json'
    shutil.copyfile(bundle / 'nanotank-build.json', manifest_path)
    staged_image.replace(output)
    checksum.replace(out / checksum.name)
    manifest_path.replace(out / manifest_path.name)
print(output)
if workspace:
    workspace.success()
    print('Packaging reports:',workspace.report_path)
