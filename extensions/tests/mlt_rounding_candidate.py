#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Evaluate a private timeremap candidate against exact sums of MLT speed samples.

LD_PRELOAD is a diagnostic mechanism only. It never modifies the SDK runtime.
"""
from fractions import Fraction
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import sys
from workspace import Workspace

ROOT = Path(__file__).resolve().parents[2]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--overlay', type=Path, help='Test an SDK-built core module instead of LD_PRELOAD')
    parser.add_argument('--edge-only', action='store_true', help='Focus on trimmed values just below integer boundaries')
    parser.add_argument('--known-only', action='store_true', help='Audit all frame choices and erroneous jumps in the original case')
    parser.add_argument('--factors-only', action='store_true', help='Focus on additional 2x/4x/16x ramp factors')
    args = parser.parse_args()
    w = Workspace('rife', 'mlt-candidate')
    runtime = ROOT/'.local-sdk/runtime/Shotcut.app'
    sources = next((ROOT/'.local-sdk/sources').glob('mlt-*/src'))
    relative = Path('src/modules/core/link_timeremap.c')
    source = w.path/'source'/relative
    source.parent.mkdir(parents=True)
    original = sources/'modules/core/link_timeremap.c'
    shutil.copyfile(original, source)
    shutil.copyfile(sources/'modules/core/CMakeLists.txt', source.parent/'CMakeLists.txt')
    patch = ROOT/'extensions/mlt-patches/timeremap-frame-precision.patch'
    w.run(['patch', '--batch', '--fuzz=0', '-p1', '-i', str(patch)],
          cwd=w.path/'source', check=True, capture_output=True)
    flags = ['cc', '-std=gnu11', '-O2', '-I'+str(sources),
             '-I'+str(ROOT/'.local-sdk/mlt-config/src/framework')]
    library = w.path/'libtimeremap-candidate.so'
    overlay_repo = None
    if args.overlay:
        sys.path.insert(0, str(ROOT/'extensions/build'))
        from mlt_overlay import verified
        verified(args.overlay)
        overlay_repo = w.path/'repository'
        overlay_repo.mkdir()
        for module in (runtime/'lib/mlt-7').glob('*.so'):
            (overlay_repo/module.name).symlink_to(module)
        (overlay_repo/'libmltcore.so').unlink()
        shutil.copyfile(args.overlay/'libmltcore.so', overlay_repo/'libmltcore.so')
    else:
        w.run(flags+['-fPIC', '-shared', str(source), '-L'+str(runtime/'lib'),
                     '-lmlt-7', '-lm', '-o', str(library)], check=True)
    probe = w.path/'probe'
    w.run(flags+['-Wall', '-Wextra', '-Werror', str(ROOT/'extensions/tests/rife_time_probe.c'),
                 '-L'+str(runtime/'lib'), '-lmlt-7', '-lm', '-o', str(probe)], check=True)
    env = dict(os.environ, LD_LIBRARY_PATH=str(runtime/'lib'),
               MLT_REPOSITORY=str(runtime/'lib/mlt-7'), MLT_DATA=str(runtime/'share/mlt-7'),
               MLT_PROFILES_PATH=str(runtime/'share/mlt-7/profiles'), RIFE_TIME_TRACE='1')

    def invoke(src, dst, brake, accelerate, order=0, mapping=None, patched=False,
               trim=0, warm=False, mode=None, static=False, factor=8):
        local = dict(env)
        local.pop('LD_PRELOAD', None)
        local.pop('RIFE_TIME_MAP', None)
        for name in ('RIFE_TIME_IN', 'RIFE_TIME_WARM', 'RIFE_TIME_MODE',
                     'RIFE_TIME_ABSOLUTE_MAP', 'RIFE_TIME_PROBE_STATIC'):
            local.pop(name, None)
        if patched:
            if overlay_repo:
                local['MLT_REPOSITORY'] = str(overlay_repo)
            else:
                local['LD_PRELOAD'] = str(library)
        if mapping:
            local['RIFE_TIME_MAP'] = mapping
        if trim:
            local['RIFE_TIME_IN'] = str(trim)
        if warm:
            local['RIFE_TIME_WARM'] = '1'
        if mode:
            local['RIFE_TIME_MODE'] = mode
            if mode=='time':
                local['RIFE_TIME_ABSOLUTE_MAP'] = '0=0;1000=40'
        if static:
            local['RIFE_TIME_PROBE_STATIC'] = '1'
        result = w.run([str(probe), str(src), str(dst), str(factor), str(brake), str(accelerate),
                        str(round(float(dst)*4)), str(order)], env=local,
                       capture_output=True, timeout=30, check=True)
        rows = {}
        speeds = {}
        for line in result.stdout.decode().splitlines():
            if line.startswith('#'):
                continue
            pos, time, duration, fps, selected = line.split(',')
            rows[int(pos)] = int(selected)
        for line in result.stderr.decode().splitlines():
            if re.fullmatch(r'\d+,-?0x[0-9a-f.]+p[+-]\d+', line):
                pos, speed = line.split(',')
                speeds[int(pos)] = Fraction(float.fromhex(speed))
        assert len(speeds) == len(rows)
        if mode or static:
            return dict(frames=len(rows)), rows
        expected = {}
        position = Fraction(trim)
        for p in sorted(rows):
            value = position*src/dst
            expected[p] = value.numerator//value.denominator
            position += speeds[p]
        errors = [dict(output=p, actual=rows[p], exact=expected[p])
                  for p in rows if rows[p]!=expected[p]]
        repeats = [p for p in sorted(rows) if p-1 in rows and rows[p]==rows[p-1]]
        # A jump is erroneous only if it differs from the exact mapping; normal
        # acceleration is allowed to skip densely interpolated source images.
        jumps = [p for p in sorted(rows) if p-1 in rows
                 if rows[p]-rows[p-1] != expected[p]-expected[p-1]]
        return dict(errors_count=len(errors), errors=errors[:8],
                    repeated_count=len(repeats), repeats=repeats[:12],
                    wrong_step_count=len(jumps), wrong_steps=jumps[:12]), rows

    if args.known_only:
        audits=[]
        for order in (0,1,2):
            before_report,before=invoke(Fraction(200),Fraction(25),20,25,order)
            after_report,after=invoke(Fraction(200),Fraction(25),20,25,order,patched=True)
            transitions=[dict(output=p,before=[before[p-1],before[p]],after=[after[p-1],after[p]])
                         for p in range(1,len(after)) if before[p]-before[p-1]!=after[p]-after[p-1]]
            assert not after_report['errors_count'] and before[135]==204 and after[135]==205
            audits.append(dict(order=order,before=before_report,after=after_report,transitions=transitions,
                               before_frames=[before[p] for p in sorted(before)],
                               after_frames=[after[p] for p in sorted(after)]))
        assert all(a['after_frames']==audits[0]['after_frames'] for a in audits)
        (w.path/'known-case.json').write_text(json.dumps(audits,indent=2)+'\n')
        print(json.dumps(dict(reports=str(w.report_path),transitions=audits[0]['transitions'])))
        w.success()
        return
    rates = [Fraction(i) for i in (25, 30, 50, 60)]+[Fraction(24000,1001), Fraction(30000,1001)]
    factors=[]
    for dst in rates:
        for factor in (2,4,16):
            base,_=invoke(dst*factor,dst,20,25,factor=factor)
            candidate,_=invoke(dst*factor,dst,20,25,factor=factor,patched=True)
            factors.append(dict(project=str(dst),factor=factor,baseline=base,candidate=candidate))
    if args.factors_only:
        (w.path/'factors.json').write_text(json.dumps(factors,indent=2)+'\n')
        print(json.dumps(dict(cases=len(factors),errors=sum(r['candidate']['errors_count'] for r in factors),reports=str(w.report_path))))
        assert all(not r['candidate']['errors_count'] for r in factors)
        w.success()
        return
    edges=[]
    for dst in rates:
        for speed in ('0.3','0.12499999999999999','-0.3','-0.125'):
            base, _ = invoke(dst*8,dst,2,2,mapping=speed,trim=3000,warm=True)
            candidate, _ = invoke(dst*8,dst,2,2,mapping=speed,trim=3000,warm=True,patched=True)
            edges.append(dict(project=str(dst),speed=speed,baseline=base,candidate=candidate))
    if args.edge_only:
        (w.path/'edges.json').write_text(json.dumps(edges,indent=2)+'\n')
        print(json.dumps(dict(errors=sum(r['candidate']['errors_count'] for r in edges),reports=str(w.report_path))))
        assert all(not r['candidate']['errors_count'] for r in edges), 'trimmed boundary candidate is unsafe'
        w.success()
        return
    reports = []
    for dst in rates:
        for src in rates:
            for brake, accelerate in ((2,2), (20,25), (13,31)):
                base, _ = invoke(src*8, dst, brake, accelerate)
                candidate, _ = invoke(src*8, dst, brake, accelerate, patched=True)
                reports.append(dict(source=str(src), project=str(dst), brake=brake,
                                    accelerate=accelerate, baseline=base, candidate=candidate))
    canonical = {}
    for patched in (False, True):
        for order in (0,1,2):
            report, rows = invoke(Fraction(200), Fraction(25), 20,25,order,patched=patched)
            canonical[f'{patched}-{order}'] = dict(report, sequence=[rows[p] for p in range(133,138)])
    constants = []
    for speed in ('0', '0.125', '0.5', '1', '0.1', '0.3', '1.5',
                  '0.12499999999999999', '0.12500000000000003',
                  '0.9999999999999999', '1.0000000000000002'):
        for dst in rates:
            base, _ = invoke(dst*8,dst,2,2,mapping=speed)
            candidate, _ = invoke(dst*8,dst,2,2,mapping=speed,patched=True)
            constants.append(dict(speed=speed, project=str(dst), baseline=base,candidate=candidate))
    seeks = []
    for dst in rates:
        for order in (1,2):
            for trim in (0,7):
                base, _ = invoke(dst*8,dst,13,31,order,trim=trim,warm=True)
                candidate, _ = invoke(dst*8,dst,13,31,order,trim=trim,warm=True,patched=True)
                seeks.append(dict(project=str(dst),order=order,trim=trim,
                                  baseline=base,candidate=candidate))
    unchanged = []
    for dst in rates:
        for mode in ('none','time'):
            _, baseline = invoke(dst*8,dst,20,25,mode=mode)
            _, candidate = invoke(dst*8,dst,20,25,mode=mode,patched=True)
            assert baseline==candidate, 'non-speed path changed'
            unchanged.append(dict(project=str(dst),mode=mode,frames=len(baseline)))
    _, static = invoke(Fraction(200),Fraction(25),20,25,patched=True,static=True)
    assert len(static)==643 and set(static.values())=={0}
    summary = dict(source_sha256=hashlib.sha256(original.read_bytes()).hexdigest(),
                   patch_sha256=hashlib.sha256(patch.read_bytes()).hexdigest(),
                   canonical=canonical, ramp_cases=reports, constant_cases=constants,
                   seek_cases=seeks, unchanged=unchanged, static_frames=len(static),
                   trimmed_boundary_cases=edges,
                   factor_cases=factors,
                   sdk_overlay=str(args.overlay) if args.overlay else None,
                   status='isolated regression; shared runtime not modified')
    (w.path/'candidate.json').write_text(json.dumps(summary,indent=2)+'\n')
    print(json.dumps(dict(canonical_sequence=canonical['True-0']['sequence'],
                         baseline_errors=sum(r['baseline']['errors_count'] for r in reports),
                         candidate_errors=sum(r['candidate']['errors_count'] for r in reports),
                         constant_errors=sum(r['candidate']['errors_count'] for r in constants),
                         seek_errors=sum(r['candidate']['errors_count'] for r in seeks),
                         reports=str(w.report_path)),indent=2))
    assert all(not r['candidate']['errors_count'] for r in reports+constants+seeks+edges+factors), 'candidate is not qualified'
    assert all(not r['errors_count'] for k,r in canonical.items() if k.startswith('True'))
    w.success()


if __name__ == '__main__':
    main()
