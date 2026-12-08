# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Exercise the normal cadence dialog in the cumulative AppImage."""
import argparse
import json
import os
from pathlib import Path
import shutil
import sys

from adaptive_cadence_quick import CFR, encode_cfr, encode_schedule
from fixtures import build as build_focused
from media import require, sha256, write_json
from workspace import Workspace


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    target = parser.add_mutually_exclusive_group(required=True)
    target.add_argument('--image', type=Path)
    target.add_argument('--appdir', type=Path)
    parser.add_argument('--case', action='append', help='Run only the named GUI case, repeatable')
    args = parser.parse_args()
    work = Workspace('adaptive-cadence', 'phase4-appimage')

    def case(name, kind, **settings):
        return dict(name=name, kind=kind, **settings)

    cases = [case('auto-2160p60', '4k-h264-short', period='2', timed=True, repeat=True),
             case('manual-2', '4k-h264-short', period='2', timed=True, mode=2),
             case('manual-wrong-6', '4k-h264-short', period='2', wrong=True, mode=6),
             case('manual-5-6', 'motif-5-6', period='11', mode=-2),
             case('phase-switch', 'phase-switch'),
             case('intact-cfr', 'intact'), case('intact-vfr', 'vfr-intact'), case('static', 'static'),
             case('cancel-and-repeat', '4k-h264-short', cancel=True),
             case('verification-and-approval', 'verified', period='7', workflow=True)]
    if args.case:
        cases = [row for row in cases if row['name'] in args.case]
        require({row['name'] for row in cases} == set(args.case), 'Unknown GUI case')
    files = {}
    scheduled = {'motif-5-6': 'P02', 'phase-switch': 'P04', 'vfr-intact': 'P08'}
    for row in cases:
        kind = row.pop('kind')
        if kind not in files:
            if kind == 'verified':
                focused = work.path/'workflow'
                manifest = build_focused(work, focused, ('P01',))
                files[kind] = focused/manifest['P01']['variants']['lossless']
            elif kind in scheduled:
                files[kind] = encode_schedule(work, kind, scheduled[kind])[0]
            else:
                files[kind] = encode_cfr(work, kind, CFR[kind])[0]
        row['file'] = files[kind].relative_to(work.path).as_posix()
    source_hashes = {k: sha256(v) for k, v in files.items()}
    write_json(work.path/'cases.json', cases)
    binary = args.image.resolve() if args.image else args.appdir.resolve()/'AppRun'
    tools = work.path/'system-tools'
    tools.mkdir()
    for name in ('mkdir', 'dirname', 'readlink'):
        tools.joinpath(name).symlink_to(shutil.which(name))
    tmp = work.path/'runtime-tmp'
    tmp.mkdir()
    appdata = work.path/'appdata'
    appdata.mkdir()
    (appdata/'shotcut.ini').write_text('language=de\n[player]\nprofile=atsc_1080p_30\noldVideoOutput=true\n')
    env = dict(os.environ, PATH=str(tools), PYTHONHOME='/invalid-external-python',
               PYTHONPATH='/invalid-external-modules', TMPDIR=str(tmp),
               APPIMAGE_EXTRACT_AND_RUN='1', SHOTCUT_WATCHDOG='1',
               QT_QPA_PLATFORM='offscreen', QT_QUICK_BACKEND='software', SDL_AUDIODRIVER='dummy',
               SHOTCUT_NANOTANK_APPDATA=str(appdata), NANOTANK_INTEGRATION_SELFTEST='1',
               NANOTANK_CADENCE_SELFTEST='1', NANOTANK_INTEGRATION_WORK=str(work.path))
    env.pop('APPDIR', None)
    with (work.path/'application.log').open('wb') as log:
        completed = work.run([str(binary)], env=env, stdout=log, stderr=log, timeout=300)
    if completed.returncode:
        # Expose only the deliberately path-free test error, not the application log.
        for line in (work.path/'application.log').read_text(errors='replace').splitlines():
            if 'Adaptive cadence GUI test: ' in line:
                print(line[line.index('Adaptive cadence GUI test: '):], file=sys.stderr)
        raise RuntimeError(f'Shotcut integration test failed, run {work.id}')
    result = json.loads((work.path/'app-results.json').read_text())
    require(len(result) == len(cases), 'Incomplete packaged GUI test run')
    require(all(sha256(path) == source_hashes[key] for key, path in files.items()), 'Source bytes changed')
    require(not any(tmp.glob('shotcut-cadence-*')), 'An abandoned cadence session remains')
    for row in result:
        print(row['case'], row['click_to_hypothesis_ms'], row['click_to_visible_diagnosis_ms'],
              row['max_gui_timer_gap_ms'], flush=True)
    work.success()
    print(f'Report test-work/reports/{work.id}', flush=True)


if __name__ == '__main__':
    main()
