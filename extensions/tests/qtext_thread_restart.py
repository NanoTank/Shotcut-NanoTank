#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Exercise the packaged MLT Rich Text filter on consecutive render workers."""
import argparse
import os
from pathlib import Path
import resource
import shlex
import subprocess

from workspace import Workspace


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--appdir', type=Path, required=True)
    args = parser.parse_args()
    bundle = args.appdir.resolve() / 'usr/bin'
    modules = bundle / 'lib/mlt-7'
    if not (modules / 'libmltqt6.so').is_file():
        parser.error('expected an unpacked Shotcut AppImage with the MLT Qt module')

    os.nice(10)
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
    work = Workspace('speedzoom', 'qtext-thread-restart')
    binary = work.path / 'qtext-thread-restart'
    source = Path(__file__).with_suffix('.cpp')
    packages = ['Qt6Widgets', 'mlt-framework-7']
    flags = shlex.split(subprocess.check_output(
        ['pkg-config', '--cflags', '--libs', *packages], text=True))
    with (work.path / 'compile.log').open('wb') as log:
        work.run(['c++', '-std=c++17', '-Wall', '-Wextra', str(source), *flags,
                  '-o', str(binary)], stdout=log, stderr=subprocess.STDOUT, check=True)

    runtime = work.path / 'runtime'
    runtime.mkdir(mode=0o700)
    env = dict(os.environ, LD_LIBRARY_PATH=str(bundle / 'lib'),
               QT_PLUGIN_PATH=str(bundle / 'lib/qt6'), QT_QPA_PLATFORM='offscreen',
               MLT_REPOSITORY=str(modules), MLT_DATA=str(bundle / 'share/mlt-7'),
               MLT_PROFILES_PATH=str(bundle / 'share/mlt-7/profiles'),
               XDG_RUNTIME_DIR=str(runtime), XDG_CONFIG_HOME=str(work.path / 'config'),
               XDG_DATA_HOME=str(work.path / 'data'), XDG_CACHE_HOME=str(work.path / 'cache'),
               XDG_STATE_HOME=str(work.path / 'state'), TMPDIR=str(work.path))
    for key in ('DISPLAY', 'WAYLAND_DISPLAY', 'DBUS_SESSION_BUS_ADDRESS'):
        env.pop(key, None)
    result = work.run([str(binary)], cwd=work.path, env=env, capture_output=True, timeout=30)
    report = result.stderr.decode(errors='replace') + f'Exit status: {result.returncode}\n'
    (work.path / 'result.log').write_text(report)
    print(report, end='')
    if result.returncode:
        raise SystemExit(1)
    work.success()


if __name__ == '__main__':
    main()
