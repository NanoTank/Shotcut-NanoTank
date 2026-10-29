#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Focused project/source-grid regression using real RIFE and exact-cut audio."""
import json
from fractions import Fraction
from pathlib import Path
import sys
from workspace import Workspace

root = Path(__file__).resolve().parents[2]
w = Workspace('rife', 'framerate')
binary = Path.home()/'Rife/rife/rife-ncnn-vulkan'
reports = []
for rate in ('25', '30000/1001', '30', '50', '60000/1001', '60'):
    source = w.path/f'source-{rate.replace("/", "-")}.mkv'
    w.run(['ffmpeg','-v','error','-n','-f','lavfi','-i',
           f'testsrc2=size=96x64:rate={rate}:duration=6','-f','lavfi','-i',
           'sine=frequency=700:sample_rate=48000:duration=6',
           '-c:v','libx264','-g','50','-bf','2','-c:a','aac',str(source)],check=True)
    result = w.run([sys.executable,str(root/'extensions/prototypes/rife/gui_worker.py'),
                    '--input',str(source),'--start','39/25','--duration','79/25',
                    '--factor','8','--directory',str(w.path/'results'),
                    '--rife-bin',str(binary),'--model',str(binary.parent/'rife-v2.3')],
                   capture_output=True,check=True,timeout=180)
    events = [json.loads(line) for line in result.stdout.decode().splitlines()]
    assert events[-1]['event'] == 'result', events[-1]
    r = events[-1]['report']
    assert abs(Fraction(r['video_duration'])-Fraction(79,25)) < Fraction(1,100000)
    assert Fraction(r['output_frames'],1)/Fraction(r['output_fps']) == Fraction(79,25)
    assert r['audio_reference_payloads_equal']
    assert r['analyzed_source_frames'] < 400
    assert max(abs(d-3.16) for d in r['audio_durations']) < .002 if r['cut_normalized'] else True
    reports.append(dict(rate=rate,**r))
    print(rate, r['output_frames'], r['output_fps'], r['audio_mode'], flush=True)
(w.path/'framerate-report.json').write_text(json.dumps(reports,indent=2)+'\n')
w.success()
print(w.report_path)
