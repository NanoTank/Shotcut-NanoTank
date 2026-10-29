#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Run the unchanged native suite against a private patched module repository."""
import argparse
import json
import os
import re
import shlex
from pathlib import Path
import shutil
import sys
from workspace import Workspace

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT/'extensions/build'))
from mlt_overlay import verified


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--overlay', type=Path, required=True)
    a = p.parse_args()
    manifest = verified(a.overlay)
    w = Workspace('rife', 'mlt-native-regression')
    fixtures = w.path/'extensions/tests'; fixtures.mkdir(parents=True)
    (fixtures/'scrolltext-formatted.html').symlink_to(ROOT/'extensions/tests/scrolltext-formatted.html')
    runtime = ROOT/'.local-sdk/runtime/Shotcut.app'
    repository = w.path/'repository'; repository.mkdir()
    for module in (runtime/'lib/mlt-7').glob('*.so'):
        (repository/module.name).symlink_to(module)
    (repository/'libmltcore.so').unlink()
    shutil.copyfile(a.overlay/'libmltcore.so', repository/'libmltcore.so')
    (repository/'libmltnanotank.so').symlink_to(ROOT/'build/integration-sdk/extensions/libmltnanotank.so')
    env = dict(os.environ, LD_LIBRARY_PATH=str(runtime/'lib'),
               MLT_REPOSITORY=str(repository), MLT_DATA=str(runtime/'share/mlt-7'),
               MLT_PROFILES_PATH=str(runtime/'share/mlt-7/profiles'),
               QT_PLUGIN_PATH=str(runtime/'lib/qt6'), QT_QPA_PLATFORM='offscreen',
               XDG_CONFIG_HOME=str(w.path/'config'), XDG_DATA_HOME=str(w.path/'data'),
               XDG_CACHE_HOME=str(w.path/'cache'))
    # Host CTest omits commands whose /work executable exists only in Docker.
    # Read the generated quoted add_test records without evaluating CMake code.
    listing = (ROOT/'build/integration-sdk/extensions/CTestTestfile.cmake').read_text()
    tests = [dict(name=name, command=shlex.split(command)) for name, command in
             re.findall(r'^add_test\(\[=\[(\w+)\]=\] (.*)\)$', listing, re.M)]
    assert len(tests)==11
    results = []
    for test in tests:
        command = [str(ROOT)+arg[5:] if arg.startswith('/work/') else arg for arg in test['command']]
        # Both the module-only and union-repository arguments use the private
        # repository. Numeric dimensions and the test executable are unchanged.
        command[1:] = [str(repository) if arg.startswith(str(ROOT/'build/integration-sdk/extensions'))
                        else arg for arg in command[1:]]
        with (w.path/(test['name']+'.log')).open('wb') as log:
            w.run(command, cwd=w.path, env=env, stdout=log, stderr=log, check=True, timeout=120)
        results.append(test['name'])
    (w.path/'native-overlay.json').write_text(json.dumps(dict(overlay=manifest, passed=results), indent=2)+'\n')
    w.success()
    print(json.dumps(dict(passed=len(results), reports=str(w.report_path))))


if __name__ == '__main__':
    main()
