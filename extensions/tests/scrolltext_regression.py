#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Run the existing short ScrollText Qt/export regression in central test storage."""
import argparse
from pathlib import Path
import sys
from workspace import Workspace
root=Path(__file__).resolve().parents[2]
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--build',type=Path,default=root/'build/integration-sdk')
p.add_argument('--runtime',type=Path,default=root/'.local-sdk/runtime/Shotcut.app')
a=p.parse_args()
w=Workspace('scrolltext','integration-regression')
try:
    with (w.path/'driver.log').open('wb') as log:
        w.run([sys.executable,str(root/'extensions/tests/scrolltext_e2e.py'),
               '--build',str(a.build.resolve()),'--runtime',str(a.runtime.resolve()),
               '--output',str(w.path),'--application','--phase1b'],
              stdout=log,stderr=log,check=True,timeout=300)
except Exception:
    # Keep failures visible even when the separate artifact upload is unavailable.
    print((w.path/'driver.log').read_text(errors='replace'),file=sys.stderr,flush=True)
    raise
print((w.path/'results.json').read_text())
w.success()
print(w.report_path)
