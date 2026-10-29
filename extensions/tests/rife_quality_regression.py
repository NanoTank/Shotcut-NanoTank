#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Test the current RIFE UI/build with isolated data and a small synthetic source."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import sys
from workspace import Workspace

ROOT = Path(__file__).resolve().parents[2]


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--gui-only', action='store_true')
    p.add_argument('--mlt-overlay', type=Path)
    p.add_argument('--compare-baseline', action='store_true')
    p.add_argument('--binary', type=Path, default=ROOT/'build/integration-sdk/src/shotcut')
    a = p.parse_args()
    w = Workspace('rife', 'quality-regression')
    runtime = ROOT/'.local-sdk/runtime/Shotcut.app'
    bundle = w.path/'bundle'
    # All directories are private; unchanged runtime files are read-only inputs.
    for directory, dirs, files in os.walk(runtime):
        dest = bundle/Path(directory).relative_to(runtime)
        dest.mkdir(parents=True, exist_ok=True)
        for name in files:
            (dest/name).symlink_to(Path(directory)/name)
    binary = bundle/'bin/shotcut'
    binary.unlink()
    shutil.copy2(a.binary, binary)
    # The launcher resolves its own path. A symlink would silently launch the
    # seed's upstream binary instead of this freshly built test binary.
    launcher = bundle/'shotcut'
    launcher.unlink()
    shutil.copy2(runtime/'shotcut', launcher)
    if a.mlt_overlay:
        sys.path.insert(0, str(ROOT/'extensions/build'))
        from mlt_overlay import verified
        manifest = verified(a.mlt_overlay)
        core = bundle/'lib/mlt-7/libmltcore.so'
        core.unlink()
        shutil.copy2(a.mlt_overlay/'libmltcore.so', core)
        (w.path/'mlt-overlay.json').write_text(json.dumps(manifest, indent=2)+'\n')
    source = w.path/'source.mov'
    w.run(['ffmpeg', '-v', 'error', '-n', '-f', 'lavfi', '-i',
           'testsrc2=size=96x64:rate=25:duration=9', '-f', 'lavfi', '-i',
           'sine=frequency=700:sample_rate=48000:duration=9', '-c:v', 'prores_ks',
           '-profile:v', '3', '-pix_fmt', 'yuv422p10le', '-c:a', 'pcm_s16le', str(source)],
          check=True, timeout=60)
    command = [sys.executable, str(ROOT/'extensions/tests/rife_gui.py'),
               '--source', str(source), '--bundle', str(bundle)]
    if a.gui_only:
        command.append('--gui-only')
    if a.compare_baseline:
        command.extend(['--baseline-core', str(runtime/'lib/mlt-7/libmltcore.so')])
    result = w.run(command, capture_output=True, timeout=900)
    (w.path/'driver.log').write_bytes(result.stdout+result.stderr)
    result.check_returncode()
    report = json.loads(result.stdout)
    report['tested_binary_sha256']=hashlib.sha256(binary.read_bytes()).hexdigest()
    (w.path/'quality-regression.json').write_text(json.dumps(report, indent=2)+'\n')
    w.success()
    print(json.dumps(dict(reports=str(w.report_path), gui_report=report['reports'],
                          full_exports=not a.gui_only)))


if __name__ == '__main__':
    main()
