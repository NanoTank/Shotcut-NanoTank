#!/usr/bin/python3
# Copyright (C) 2026 NanoTank.
# SPDX-License-Identifier: GPL-3.0-or-later
"""Pinned official portable runtime + matching MLT headers, only in .local-sdk."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import shutil
import subprocess
import tarfile
import tempfile

from appimage_inputs import asset_path
root = Path(__file__).resolve().parents[2]
lock = json.loads((root/'extensions/build/appimage.lock.json').read_text())
parser = argparse.ArgumentParser()
parser.add_argument('--download',action='store_true')
args = parser.parse_args()
for asset in lock['assets']:
    path = asset_path(asset['file'])
    if not path.exists():
        if not args.download:
            raise RuntimeError(f"Missing pinned input {asset['file']}; use ./build.sh")
        path.parent.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(dir=path.parent) as staging:
            download = Path(staging) / path.name
            print(f"Downloading {path.name}", flush=True)
            subprocess.run(['curl', '-fL', '--retry', '2', asset['url'], '-o', str(download)],
                           check=True)
            if hashlib.sha256(download.read_bytes()).hexdigest() != asset['sha256']:
                raise RuntimeError(f"SHA-256 mismatch for downloaded {path.name}")
            download.replace(path)
    elif hashlib.sha256(path.read_bytes()).hexdigest() != asset['sha256']:
        raise RuntimeError(f"SHA-256 mismatch: {path}. Remove this cache file and retry.")


def extract_input(archive, destination):
    if destination.is_dir():
        return
    destination.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=destination.parent) as staging:
        with tarfile.open(archive) as tar:
            tar.extractall(staging, filter='data')
        (Path(staging) / destination.name).rename(destination)


portable = asset_path('shotcut-portable.txz')
runtime_dir = root / '.local-sdk/runtimes' / portable.parent.name
runtime = runtime_dir / 'Shotcut.app'
extract_input(portable, runtime)
versions = (runtime / 'versions').read_text()
for name, sha in [('mlt', lock['mlt_commit']), ('FFmpeg', lock['ffmpeg_commit'])]:
    if f'{name} {sha} ' not in versions:
        raise RuntimeError(f'Runtime source mismatch: {name}')

runtime_link = root / '.local-sdk/runtime'
if runtime_link.is_dir() and not runtime_link.is_symlink():
    legacy = Path(tempfile.mkdtemp(prefix='legacy-runtime-', dir=runtime_link.parent))
    runtime_link.rename(legacy / 'runtime')
if not runtime_link.is_symlink() or runtime_link.resolve() != runtime_dir:
    with tempfile.TemporaryDirectory(dir=runtime_link.parent) as staging:
        link = Path(staging) / 'runtime'
        link.symlink_to(Path('runtimes') / runtime_dir.name)
        link.replace(runtime_link)

sources = root / '.local-sdk/sources'
mlt = sources / ('mlt-' + lock['mlt_commit'])
extract_input(asset_path('mlt.tar.gz'), mlt)
mlt_project = (mlt / 'CMakeLists.txt').read_text()
mlt_version = re.search(r'project\(MLT\s+VERSION\s+(7\.\d+\.\d+)', mlt_project)
if not mlt_version:
    raise RuntimeError('The pinned MLT source does not declare a supported MLT 7 version')
# Generated at container path /work; these files never enter version control.
pc=root/'.local-sdk/sdk-pkgconfig';pc.mkdir(exist_ok=True)
for name,lib,include in [('mlt-framework-7','mlt-7',''),('mlt++-7','mlt++-7','/mlt++')]:
    (pc/(name+'.pc')).write_text(f'''prefix=/work/.local-sdk/runtime/Shotcut.app
libdir=${{prefix}}/lib
includedir=/work/.local-sdk/sources/mlt-{lock['mlt_commit']}/src
Name: {name}
Description: Pinned official Shotcut runtime ABI
Version: {mlt_version[1]}
Libs: -L${{libdir}} -l{lib}
Cflags: -I${{includedir}}{include} -I${{includedir}} -I/work/.local-sdk/mlt-config/src/framework
'''+('Requires: mlt-framework-7\n' if include else ''))
print('Verified pinned SDK inputs, MLT headers and official Qt/MLT/FFmpeg runtime.')
