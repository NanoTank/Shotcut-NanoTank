#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Bounded diagnosis of installed MLT frame selection; does not alter references.

The known rounding defect is recorded explicitly, not declared fixed. Unique
source markers distinguish repeated source selection from identical scene content.
"""
import argparse
import copy
from decimal import Decimal, ROUND_FLOOR
import json
import math
import os
from pathlib import Path
import xml.etree.ElementTree as ET
from workspace import Workspace

ROOT = Path(__file__).resolve().parents[2]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--reference', type=Path,
                        default=ROOT/'test-work/rife/gui-qcm31skj/ramp-pitch0.mlt')
    args = parser.parse_args()
    workspace = Workspace('rife', 'timing-diagnosis')
    work = workspace.path
    bundle = ROOT/'.local-sdk/runtime/Shotcut.app'
    env = dict(os.environ, LD_LIBRARY_PATH=str(bundle/'lib'),
               MLT_REPOSITORY=str(bundle/'lib/mlt-7'), MLT_DATA=str(bundle/'share/mlt-7'),
               MLT_PROFILES_PATH=str(bundle/'share/mlt-7/profiles'),
               QT_QPA_PLATFORM='offscreen', QT_PLUGIN_PATH=str(bundle/'lib/qt6'),
               XDG_CONFIG_HOME=str(work/'config'), XDG_DATA_HOME=str(work/'data'),
               XDG_CACHE_HOME=str(work/'cache'))
    sources = next((ROOT/'.local-sdk/sources').glob('mlt-*/src'))
    probe = work/'time-probe'
    workspace.run(['cc', '-std=gnu11', '-Wall', '-Wextra', '-Werror',
                   '-I'+str(sources), '-I'+str(ROOT/'.local-sdk/mlt-config/src/framework'),
                   str(ROOT/'extensions/tests/rife_time_probe.c'), '-L'+str(bundle/'lib'),
                   '-lmlt-7', '-lm', '-o', str(probe)], check=True)

    def run(source_fps, fps, factor, brake, accelerate, order=0, static=False):
        probe_env = dict(env)
        probe_env.pop('RIFE_TIME_PROBE_STATIC', None)
        if static:
            probe_env['RIFE_TIME_PROBE_STATIC'] = '1'
        text = workspace.run([str(probe), str(source_fps), str(fps), str(factor),
                              str(brake), str(accelerate), str(4*fps), str(order)],
                             env=probe_env, capture_output=True, check=True, timeout=30).stdout.decode()
        header, *lines = text.splitlines()
        length = int(header.split()[1].split('=')[1])
        rows = {}
        for line in lines:
            if line.startswith('#'):
                prefix = f'# edited_length={length} out={length-1} covered='
                assert line.startswith(prefix)
                edited_coverage = float(line[len(prefix):])
                assert edited_coverage < 4, 'a slower edited curve now misses source content'
                continue
            p, time, duration, native_fps, selected = line.split(',')
            rows[int(p)] = dict(time=float(time), duration=float(duration),
                                fps=float(native_fps), selected=int(selected))
        assert len(rows) == length
        slow = 1/factor
        plateau_end = length-accelerate
        def speed(p):
            if p < brake:
                return 1+(slow-1)*(1-math.cos(math.pi*p/(brake-1)))/2
            if p <= plateau_end:
                return slow
            return slow+(1-slow)*(1-math.cos(math.pi*(p-plateau_end)/(accelerate-1)))/2
        # Decimal accumulation separates summation error from actual animation.
        t = Decimal(0)
        errors = []
        for p in range(length):
            row = rows[p]
            assert abs(row['time']-float(t)) < 1e-10
            assert abs(row['duration']*fps-speed(p)) < 1e-9
            actual_position = math.floor(row['time']*row['fps'])
            assert row['selected'] == (0 if static else actual_position)
            exact_position = t * Decimal(str(row['fps']))
            # Distinguish floor semantics from rounding across an integer boundary.
            nearest = round(exact_position)
            expected = nearest if abs(exact_position-nearest) < Decimal('1e-10') else int(exact_position.to_integral_value(rounding=ROUND_FLOOR))
            if actual_position != expected:
                errors.append(dict(output=p, actual=actual_position, expected=expected))
            t += Decimal(str(speed(p)))/Decimal(fps)
        assert t >= Decimal(4)-Decimal('1e-10')
        assert t-Decimal(str(rows[length-1]['duration'])) < Decimal(4)+Decimal('1e-10')
        duplicates = [p for p in range(1, length) if rows[p]['selected']==rows[p-1]['selected']]
        boundaries = sorted(set(p for b in (0, brake-1, brake, plateau_end, length-1)
                                for p in (b-1, b, b+1) if 0 <= p < length))
        return dict(source_fps=source_fps, project_fps=fps, factor=factor,
                    static_content=static,
                    brake=brake, accelerate=accelerate, order=order, length=length,
                    rounding_error_count=len(errors), rounding_errors=errors[:8],
                    repeated_selection_count=len(duplicates), repeated_selection=duplicates[:16],
                    complete_coverage=True, edited_length_unchanged=True,
                    edited_coverage_seconds=edited_coverage,
                    boundaries={p:rows[p] for p in boundaries}), rows

    cases = []
    # All requested source/project rates, plus non-integral sources. No GPU reruns:
    # timeremap operates on the already dense interpolation output frame rate.
    for fps in (25, 30, 50, 60):
        for source in (25, 30, 50, 60, 30000/1001, 60000/1001):
            for brake, accelerate in ((2, 2), (20, 25), (fps, fps//2)):
                report, _ = run(source*8, fps, 8, brake, accelerate)
                cases.append(report)
    canonical, rows = run(200, 25, 8, 20, 25)
    assert canonical['length'] == 643
    assert rows[134]['selected'] == rows[135]['selected'] == 204
    assert rows[135]['time']*200 < 205
    for order in (1, 2):
        report, _ = run(200, 25, 8, 20, 25, order)
        cases.append(report)
    for factor in (2, 4, 16):
        report, _ = run(25*factor, 25, factor, 20, 25)
        cases.append(report)
    report, _ = run(200, 25, 8, 20, 25, static=True)
    assert report['repeated_selection_count']==642 and report['length']==643
    cases.append(report)

    def hashes(path):
        data = workspace.run(['ffmpeg', '-v', 'error', '-i', str(path), '-map', '0:v:0',
                              '-pix_fmt', 'yuv422p', '-f', 'framehash', '-hash', 'sha256', '-'],
                             capture_output=True, check=True, timeout=120).stdout.decode()
        return [s.split(',')[-1].strip() for s in data.splitlines() if not s.startswith('#')]

    # Re-export the retained actual GUI chain, preserving its source/map, at a
    # small diagnostic resolution. Neither the old media nor project is modified.
    root = ET.parse(args.reference).getroot()
    chain = root.find('chain')
    resource = chain.find("property[@name='resource']").text
    assert Path(resource).is_file()
    profile = root.find('profile')
    profile.set('width', '160'); profile.set('height', '90')
    xml = work/'reproduced.mlt'
    ET.ElementTree(root).write(xml)
    def render(xml, output):
        with (work/(output.stem+'.log')).open('wb') as log:
            workspace.run([str(bundle/'bin/melt'), str(xml), '-consumer', f'avformat:{output}',
                           'vcodec=ffv1', 'pix_fmt=yuv422p', 'an=1', 'real_time=-1', 'threads=1'],
                          env=env, stdout=log, stderr=log, check=True, timeout=180)
    output = work/'reproduced.mkv'
    render(xml, output)
    actual = hashes(output)
    assert len(actual)==643 and actual[134]==actual[135]
    native = ET.Element('mlt', producer='samples')
    native_profile = copy.deepcopy(profile)
    native_profile.set('frame_rate_num', '200')
    native.append(native_profile)
    nc = ET.SubElement(native, 'chain', id='native')
    for key, value in {'resource':resource, 'mlt_service':'avformat'}.items():
        ET.SubElement(nc, 'property', name=key).text=value
    playlist = ET.SubElement(native, 'playlist', id='samples')
    for p in (203, 204, 205, 206):
        ET.SubElement(playlist, 'entry', producer='native', **{'in':str(p), 'out':str(p)})
    native_xml = work/'native.mlt'
    ET.ElementTree(native).write(native_xml)
    native_output = work/'native.mkv'
    render(native_xml, native_output)
    native_hashes = hashes(native_output)
    assert len(set(native_hashes))==4, 'reference RIFE images must be distinct'
    assert actual[133:138]==[native_hashes[i] for i in (0, 1, 1, 2, 3)]
    report = dict(canonical=canonical, cases=cases, cases_count=len(cases),
                  actual_gui_chain_reproduced=True, rife_source_frames_distinct=True,
                  actual_output_133_to_137=[203, 204, 204, 205, 206],
                  renderer_modified=False, defect_fixed=False)
    (work/'timing-diagnosis.json').write_text(json.dumps(report, indent=2)+'\n')
    workspace.success()
    print(json.dumps(dict(reports=str(workspace.report_path), cases=len(cases),
                          actual_gui_chain_reproduced=True, defect_fixed=False)))


if __name__ == '__main__':
    main()
