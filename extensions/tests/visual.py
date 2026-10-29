#!/usr/bin/python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Prepare review videos from the successfully checked AE-Warp export suite."""
import argparse,json,subprocess,sys,os
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
parser=argparse.ArgumentParser();parser.add_argument('--bundle',type=Path)
parser.add_argument('--input-run',type=Path,help='Existing checked render workspace; normally supplied by render.py --review')
args=parser.parse_args()
if not args.input_run:
 os.execv(sys.executable,[sys.executable,str(ROOT/'extensions/tests/render.py'),'--review',
                         *(['--bundle',str(args.bundle)] if args.bundle else [])])
work=args.input_run.resolve()
if not (work.is_relative_to(ROOT/'test-work') or work.is_relative_to(ROOT/'build')):
 parser.error('Review inputs must be project-owned test artifacts')
report=json.loads((work/'results.json').read_text())
assert len(report)==23 and all(row['audio_identical'] and row['max_channel_error']<=1 for row in report)
ffmpeg=args.bundle.resolve()/'ffmpeg' if args.bundle else Path('/usr/bin/ffmpeg')
out=work/'review';out.mkdir(exist_ok=True)
html=['<!doctype html><meta charset="utf-8"><title>SpeedZoom – Benutzerprüfung</title><style>body{background:#222;color:#eee;font-family:sans-serif;max-width:1200px;margin:auto}video{width:100%}img{width:24%}</style><h1>SpeedZoom: native AE-Warp-Benutzerprüfung</h1><p>Bewegte Testmotive, 30 FPS. Presets und Custom gegen eingefrorenen nativen Renderer geprüft. Kein Ersatz für eigene Clips.</p>']
for name in ('reference','gentle','extreme','custom'):
 source=work/f'30-{name}.mkv';target=out/f'{name}.mp4'
 subprocess.run(list(map(str,[ffmpeg,'-v','error','-y','-stream_loop','3','-i',source,'-c:v','libx264','-crf','16','-pix_fmt','yuv420p','-c:a','aac',target])),check=True)
 html.append(f'<h2>{name}</h2><video controls loop src="{name}.mp4"></video>')
 for n in (0,12,13,25):
  frame=out/f'{name}-{n:02}.png'
  subprocess.run(list(map(str,[ffmpeg,'-v','error','-y','-i',source,'-vf',f'select=eq(n\\,{n})','-frames:v','1',frame])),check=True)
  html.append(f'<a href="{frame.name}"><img src="{frame.name}" title="Frame {n}"></a>')
(out/'index.html').write_text('\n'.join(html));(out/'results.json').write_text(json.dumps(report,indent=2)+'\n')
print('Review:',out/'index.html')
