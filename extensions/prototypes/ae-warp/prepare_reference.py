#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Read the user-provided tutorial; derived frames remain local and out of Git."""
import argparse,hashlib,json,subprocess
from pathlib import Path

ROOT=Path(__file__).resolve().parents[3]
parser=argparse.ArgumentParser()
parser.add_argument('--video',required=True,type=Path)
parser.add_argument('--output',type=Path,default=Path('build/ae-reference-analysis'))
args=parser.parse_args();out=ROOT/args.output;out.mkdir(parents=True,exist_ok=True)
video=args.video.resolve()
def run(command):subprocess.run([str(x) for x in command],check=True,stdin=subprocess.DEVNULL)
# Layout changes during the recording. Early clean footage uses x648; late
# Optics Compensation comparisons use x700. Both viewports are 1440x810.
for name,time,x in [('road-source',0,648),('lake-source',5,648),('lens-input',165,700),('lens-output',168,700)]:
    run(['ffmpeg','-v','error','-y','-ss',time,'-i',video,'-frames:v','1','-vf',f'crop=1440:810:{x}:130',out/f'{name}.png'])
# A short local reference excerpt, not redistribution of the tutorial.
start=180.883
run(['ffmpeg','-v','error','-y','-ss',start,'-i',video,'-t',26/30,'-an',
     '-vf','crop=1440:810:700:130,fps=30,scale=640:360','-c:v','libx264','-crf','16',out/'reference-transition.mp4'])
for n in [0,3,8,11,12,13,14,16,20,25]:
    run(['ffmpeg','-v','error','-y','-i',out/'reference-transition.mp4','-vf',f'select=eq(n\\,{n})','-frames:v','1',out/f'reference-{n:02d}.png'])
meta=dict(sha256=hashlib.sha256(video.read_bytes()).hexdigest(),duration_seconds=183.763,
          source_fps=60,composition_fps=30,source_resolution=[2560,1440],
          stills={'road':0,'lake':5,'lens_input':165,'lens_output':168},
          crop_early=[648,130,1440,810],crop_late=[700,130,1440,810],
          reference_excerpt_start=start,excerpt_alignment='approximate screen playback, not original footage frame clock',
          screenshot_limitations='recording compression, AE viewport sampling/UI, moving original footage; source stills at different footage times')
(out/'source-manifest.json').write_text(json.dumps(meta,indent=2)+'\n')
print('Prepared local same-motif reference frames and short excerpt:',out)
