#!/usr/bin/python3
# Copyright (C) 2026 NanoTank.
# SPDX-License-Identifier: GPL-3.0-or-later
"""Prepare a pinned Shotcut source and a project-local development overlay; no root."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import tarfile

ROOT = Path(__file__).resolve().parents[2]
LOCK = json.loads((ROOT / 'extensions/build/kubuntu-26.04.lock.json').read_text())
parser = argparse.ArgumentParser()
parser.add_argument('--download', action='store_true', help='Allow downloading pinned archives')
args = parser.parse_args()

def checked_file(path, url, sha):
    path.parent.mkdir(parents=True, exist_ok=True)
    if not path.exists():
        if not args.download:
            raise RuntimeError(f'Missing {path}; rerun with --download')
        subprocess.run(['curl', '-fL', '--retry', '2', url, '-o', str(path)], check=True)
    if hashlib.sha256(path.read_bytes()).hexdigest() != sha:
        raise RuntimeError(f'SHA-256 mismatch: {path}')

# Private Qt headers must match the host runtime exactly. Never use the AppImage Qt here.
for name, expected in LOCK['host_packages'].items():
    actual = subprocess.check_output(['dpkg-query', '-W', '-f=${Version}', name], text=True).strip()
    if actual != expected:
        raise RuntimeError(f'Host dependency mismatch: {name}: {actual}, expected {expected}')

prefix = ROOT / '.local-sdk/usr'
for item in LOCK['local_packages']:
    path = ROOT / '.local-sdk/downloads' / item['file']
    checked_file(path, item['url'], item['sha256'])
    subprocess.run(['dpkg-deb', '-x', str(path), str(prefix.parent)], check=True)

# Relocate the same-version host Qt CMake configuration alongside the extracted headers.
for src in Path('/usr/lib/x86_64-linux-gnu/cmake').glob('Qt6*'):
    if src.is_dir():
        shutil.copytree(src, prefix / 'lib/x86_64-linux-gnu/cmake' / src.name,
                        symlinks=True, dirs_exist_ok=True)

def overlay(src, dst):
    if not dst.exists() and not dst.is_symlink():
        dst.parent.mkdir(parents=True, exist_ok=True)
        dst.symlink_to(src)
    elif src.is_dir() and dst.is_dir() and not dst.is_symlink():
        for child in src.iterdir():
            overlay(child, dst / child.name)

for name in ['include/x86_64-linux-gnu/qt6', 'lib/qt6', 'lib/x86_64-linux-gnu/qt6']:
    overlay(Path('/usr') / name, prefix / name)
lib = prefix / 'lib/x86_64-linux-gnu'
for pattern in ['libQt6*.so*', 'libfftw*.so*', 'libxkbcommon.so*']:
    for src in Path('/usr/lib/x86_64-linux-gnu').glob(pattern):
        overlay(src, lib / src.name)
for src in Path('/usr/bin').iterdir():
    if 'qt' in src.name.lower() or 'qmake' in src.name:
        overlay(src, prefix / 'bin' / src.name)
# Debian .pc files use /usr even when extracted into a private prefix.
for name in ['fftw3', 'xkbcommon']:
    pc = lib / 'pkgconfig' / (name + '.pc')
    pc.write_text(pc.read_text().replace('prefix=/usr', 'prefix=' + str(prefix)))

print('Prepared matching development files under .local-sdk; no system packages installed.')
