#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Build versioned MLT modules from verified inputs in the pinned SDK.

The shared portable runtime and extracted reference sources are never modified.
The MLT framework ABI remains the official one.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tarfile

from appimage_inputs import asset_path

ROOT = Path(__file__).resolve().parents[2]
PATCH = ROOT/'extensions/mlt-patches/timeremap-frame-precision.patch'
QTEXT_PATCH = ROOT/'extensions/mlt-patches/qtext-render-thread.patch'
MODULE_HASHES = {'libmltcore.so': 'module_sha256', 'libmltqt6.so': 'qt_module_sha256'}


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def inputs():
    lock = json.loads((ROOT/'extensions/build/appimage.lock.json').read_text())
    return dict(mlt_commit=lock['mlt_commit'], sdk_image=lock['sdk_image'],
                recipe_sha256=sha(Path(__file__)),
                patch_sha256=sha(PATCH),
                qtext_patch_sha256=sha(QTEXT_PATCH),
                archive_sha256=next(a['sha256'] for a in lock['assets'] if a['file']=='mlt.tar.gz'))


def default_directory():
    key = hashlib.sha256(json.dumps(inputs(), sort_keys=True).encode()).hexdigest()[:16]
    return ROOT/'build/mlt-timeremap'/key


def check_manifest(manifest, directory):
    if manifest['inputs'] != inputs() or any(
        sha(directory / name) != manifest.get(key) for name, key in MODULE_HASHES.items()
    ):
        raise RuntimeError('MLT overlay inputs or module hash mismatch; rebuild in a fresh directory')
    if manifest['long_double_mantissa'] < 64:
        raise RuntimeError('MLT overlay requires at least 64 long-double mantissa bits')


def verified(directory):
    directory = Path(directory)
    manifest = json.loads((directory/'mlt-overlay.json').read_text())
    check_manifest(manifest, directory)
    return manifest


def install_overlay(directory, destination):
    manifest = verified(directory)
    destination = Path(destination).resolve()
    if not destination.is_relative_to(ROOT/'build'):
        raise RuntimeError('MLT overlay installation is restricted to project build outputs')
    modules = destination/'lib/mlt-7'
    modules.mkdir(parents=True, exist_ok=True)
    for name in MODULE_HASHES:
        target = modules / name
        if target.is_symlink():
            target.unlink()
        shutil.copyfile(Path(directory) / name, target)
    (destination/'nanotank-mlt.json').write_text(json.dumps(manifest, indent=2)+'\n')


def verified_install(destination):
    destination = Path(destination)
    manifest = json.loads((destination/'nanotank-mlt.json').read_text())
    check_manifest(manifest, destination/'lib/mlt-7')
    return manifest


def qt_services(module):
    symbols = subprocess.check_output(['nm', '-D', '--defined-only', str(module)], text=True)
    return {name for line in symbols.splitlines() if (name := line.split()[-1]).endswith('_init')}


def build(directory):
    directory = directory.resolve()
    if (directory/'mlt-overlay.json').is_file():
        verified(directory)
        return
    if directory.exists():
        raise RuntimeError(f'Incomplete existing MLT build retained: {directory}; use a fresh output')
    # The overlay uses the Qt environment of the pinned Linux x86_64 SDK.
    qt_version = json.loads((ROOT/'extensions/build/appimage.lock.json').read_text())['qt']
    qt = Path('/root/Qt') / qt_version / 'gcc_64/bin/qmake'
    if not qt.is_file() or subprocess.check_output([str(qt), '-query', 'QT_VERSION'], text=True).strip() != qt_version:
        raise RuntimeError('Build the MLT overlay inside the pinned official SDK image')
    if os.getuid() == 0:
        raise RuntimeError('Run as the mounted project owner, not root (see sdk-build.sh)')
    macros = subprocess.check_output(['cc', '-dM', '-E', '-'], input=b'').decode()
    bits = int(re.search(r'#define __LDBL_MANT_DIG__ (\d+)', macros)[1])
    if bits < 64 or '#define __x86_64__ 1' not in macros:
        raise RuntimeError('Unqualified precision/architecture for the NanoTank MLT overlay')
    wanted = inputs()
    archive = asset_path('mlt.tar.gz')
    if sha(archive) != wanted['archive_sha256']:
        raise RuntimeError('Pinned MLT archive checksum mismatch')
    directory.mkdir(parents=True)
    with tarfile.open(archive) as tar:
        tar.extractall(directory/'source', filter='data')
    source = directory/'source'/('mlt-'+wanted['mlt_commit'])
    with (directory/'build.log').open('wb') as log:
        def run(command):
            subprocess.run(command, check=True, stdout=log, stderr=log)
        run(['patch', '--batch', '--fuzz=0', '-p1', '-i', str(PATCH), '-d', str(source)])
        run(['patch', '--batch', '--fuzz=0', '-p1', '-i', str(QTEXT_PATCH), '-d', str(source)])
        options = ['-D'+name+'=OFF' for name in re.findall(r'^option\((MOD_[A-Z0-9]+)',
                                                          (source/'CMakeLists.txt').read_text(), re.M)]
        run(['cmake', '-S', str(source), '-B', str(directory/'cmake'), '-G', 'Ninja',
             '-DCMAKE_BUILD_TYPE=Release', '-DCMAKE_SKIP_RPATH=ON',
             '-DCLANG_FORMAT=OFF', '-DBUILD_TESTING=OFF', '-DBUILD_TESTS_WITH_QT6=OFF',
             *options, '-DMOD_QT6=ON',
             f'-DCMAKE_PREFIX_PATH={qt.parents[1]}'])
        run(['cmake', '--build', str(directory/'cmake'), '--target', 'mltcore', 'mltqt6',
             '--parallel', os.environ.get('SHOTCUT_JOBS', '6')])
    for name in MODULE_HASHES:
        modules = list((directory/'cmake').rglob(name))
        if len(modules) != 1:
            raise RuntimeError(f'Expected exactly one built {name}')
        shutil.copyfile(modules[0], directory / name)
    bundled_qt = ROOT/'.local-sdk/runtime/Shotcut.app/lib/mlt-7/libmltqt6.so'
    if qt_services(directory/'libmltqt6.so') != qt_services(bundled_qt):
        raise RuntimeError('Built MLT Qt services differ from the pinned runtime')
    manifest = dict(inputs=wanted,
                    **{key: sha(directory / name) for name, key in MODULE_HASHES.items()},
                    long_double_mantissa=bits,
                    compiler=subprocess.check_output(['cc', '--version'], text=True).splitlines()[0],
                    floating_point='Release; timeremap only: -fno-fast-math -ffp-contract=off',
                    scope='Linux x86_64 core and Qt modules; official framework unchanged')
    (directory/'mlt-overlay.json').write_text(json.dumps(manifest, indent=2)+'\n')
    verified(directory)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--output', type=Path, default=default_directory())
    p.add_argument('--install', type=Path, help='Overlay verified module into a project-local build install')
    a = p.parse_args()
    build(a.output)
    if a.install:
        install_overlay(a.output, a.install)
    print(a.output)


if __name__ == '__main__':
    main()
