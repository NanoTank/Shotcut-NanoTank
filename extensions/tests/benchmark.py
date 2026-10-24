#!/usr/bin/python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Decode + transition benchmark, without GUI upload/display or audio playback.
Run visual.py first. null real_time=-1 renders every frame without realtime drops.
--exports additionally produces five-frame FFV1/RGB HD/4K files at all four FPS.
"""
import argparse
import json
import os
from pathlib import Path
import subprocess
import time
import xml.etree.ElementTree as ET
parser=argparse.ArgumentParser()
parser.add_argument('--bundle',required=True,type=Path)
parser.add_argument('--exports',action='store_true')
args=parser.parse_args()
root=Path(__file__).resolve().parents[2];bundle=args.bundle.resolve()
work=root/'build/p2-preview-benchmark';work.mkdir(parents=True,exist_ok=True)
env=dict(os.environ,MLT_REPOSITORY=str(bundle/'lib/mlt-7'),MLT_DATA=str(bundle/'share/mlt-7'),
         MLT_PROFILES_PATH=str(bundle/'share/mlt-7/profiles'),LD_LIBRARY_PATH=str(bundle/'lib'),
         QT_PLUGIN_PATH=str(bundle/'lib/qt6'),QT_QPA_PLATFORM='offscreen',
         XDG_CONFIG_HOME=str(root/'appdata/benchmark/config'),XDG_DATA_HOME=str(root/'appdata/benchmark/data'))
results=[]
for width,height in [(960,540),(1920,1080),(3840,2160)]:
    for fps in [25,30,50,60]:
        for blur in [0,0.6]:
            graph=ET.parse(root/'build/p2-visual/blur-60.mlt')
            profile=graph.find('profile');profile.set('width',str(width));profile.set('height',str(height));profile.set('frame_rate_num',str(fps))
            for node in graph.iter():
                if 'out' in node.attrib:node.set('out',str(fps-1))
            graph.find(".//property[@name='motion_blur']").text=str(blur)
            tag=f'{width}x{height}-{fps}-blur{blur}';path=work/f'{tag}.mlt';graph.write(path)
            command=[bundle/'bin/melt',path,'-consumer','null','real_time=-1',
                     'mlt_image_format=rgba','video_off=0','audio_off=1']
            with (work/f'{tag}.log').open('wb') as log:
                start=time.monotonic()
                subprocess.run(['/usr/bin/time','-o',str(work/f'{tag}.time'),'-f','%U %S %M']+[str(x) for x in command],
                               env=env,stdin=subprocess.DEVNULL,stdout=log,stderr=subprocess.STDOUT,check=True,timeout=120)
            wall=time.monotonic()-start
            user,system,rss=map(float,(work/f'{tag}.time').read_text().split())
            row=dict(width=width,height=height,fps=fps,blur=blur,wall_seconds=wall,
                     cpu_seconds=user+system,peak_rss_kib=int(rss),frames=fps)
            results.append(row);print(json.dumps(row),flush=True)
        if args.exports and width>=1920:
            # Entire image requested and encoded; retain a short actual export.
            for node in graph.iter():
                if 'out' in node.attrib:node.set('out','4')
            export_path=work/f'{width}x{height}-{fps}-export.mlt';graph.write(export_path)
            output=export_path.with_suffix('.mkv')
            with export_path.with_suffix('.log').open('wb') as log:
                subprocess.run([str(bundle/'bin/melt'),str(export_path),'-consumer',f'avformat:{output}',
                                'vcodec=ffv1','pix_fmt=bgra','an=1','real_time=-1','threads=1'],env=env,
                               stdin=subprocess.DEVNULL,stdout=log,stderr=subprocess.STDOUT,check=True,timeout=120)
            rgb=subprocess.check_output([str(bundle/'ffmpeg'),'-v','error','-i',str(output),'-vf','scale=16:9',
                                         '-pix_fmt','rgb24','-f','rawvideo','-'])
            assert len(rgb)==5*16*9*3, 'High-resolution export frame count'
(work/'results.json').write_text(json.dumps(results,indent=2)+'\n')
