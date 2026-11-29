#!/usr/bin/python3
# Copyright (C) 2026 NanoTank.
# SPDX-License-Identifier: GPL-3.0-or-later
"""Pinned official portable runtime + matching MLT headers, only in .local-sdk."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import tarfile
root = Path(__file__).resolve().parents[2]
lock = json.loads((root/'extensions/build/appimage.lock.json').read_text())
parser = argparse.ArgumentParser()
parser.add_argument('--download',action='store_true')
args = parser.parse_args()
cache=root/'.local-sdk/downloads'
cache.mkdir(parents=True,exist_ok=True)
for asset in lock['assets']:
    path=cache/asset['file']
    if not path.exists():
        if not args.download: raise RuntimeError(f'Missing {path}; use --download')
        path.parent.mkdir(parents=True,exist_ok=True)
        url = asset['url']
        headers = []
        if asset['file'].startswith('adaptive/') and 'release_asset_id' in asset:
            url = f"https://api.github.com/repos/astral-sh/python-build-standalone/releases/assets/{asset['release_asset_id']}"
            headers = ['-H','Accept: application/octet-stream']
        subprocess.run(['curl','-fL','--retry','2',*headers,url,'-o',str(path)],check=True)
    if hashlib.sha256(path.read_bytes()).hexdigest()!=asset['sha256']:
        raise RuntimeError(f'SHA-256 mismatch: {path}')
runtime=root/'.local-sdk/runtime/Shotcut.app'
if not runtime.exists():
    with tarfile.open(cache/'shotcut-portable.txz') as tar:
        tar.extractall(root/'.local-sdk/runtime',filter='data')
versions=(runtime/'versions').read_text()
for name,sha in [('mlt',lock['mlt_commit']),('FFmpeg',lock['ffmpeg_commit'])]:
    if f'{name} {sha} ' not in versions:raise RuntimeError(f'Runtime source mismatch: {name}')
sources=root/'.local-sdk/sources'
mlt=sources/('mlt-'+lock['mlt_commit'])
if not mlt.exists():
    with tarfile.open(cache/'mlt.tar.gz') as tar:tar.extractall(sources,filter='data')
# Generated at container path /work; these files never enter version control.
pc=root/'.local-sdk/sdk-pkgconfig';pc.mkdir(exist_ok=True)
for name,lib,include in [('mlt-framework-7','mlt-7',''),('mlt++-7','mlt++-7','/mlt++')]:
    (pc/(name+'.pc')).write_text(f'''prefix=/work/.local-sdk/runtime/Shotcut.app
libdir=${{prefix}}/lib
includedir=/work/.local-sdk/sources/mlt-{lock['mlt_commit']}/src
Name: {name}
Description: Pinned official Shotcut runtime ABI
Version: 7.41.0
Libs: -L${{libdir}} -l{lib}
Cflags: -I${{includedir}}{include} -I${{includedir}} -I/work/.local-sdk/mlt-config/src/framework
'''+('Requires: mlt-framework-7\n' if include else ''))
print('Verified pinned SDK inputs, MLT headers and official Qt/MLT/FFmpeg runtime.')
