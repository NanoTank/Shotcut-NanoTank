#!/usr/bin/python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Generate reproducible P2 visual review sequences; never touches application settings.
Rows of comparison.png: blur 0/60/100%; 3 seconds, zoom 8x, peak 50%.
This supports visual inspection; it is not an automatic perceptual acceptance test.
"""
import argparse
import os
from pathlib import Path
import subprocess
import xml.etree.ElementTree as ET

parser=argparse.ArgumentParser()
parser.add_argument('--bundle',required=True,type=Path)
parser.add_argument('--output',type=Path,default=Path('build/p2-visual'))
args=parser.parse_args()
root=Path(__file__).resolve().parents[2]
bundle=args.bundle.resolve();work=(root/args.output).resolve();work.mkdir(parents=True,exist_ok=True)
env=dict(os.environ,MLT_REPOSITORY=str(bundle/'lib/mlt-7'),MLT_DATA=str(bundle/'share/mlt-7'),
         MLT_PROFILES_PATH=str(bundle/'share/mlt-7/profiles'),LD_LIBRARY_PATH=str(bundle/'lib'),
         QT_PLUGIN_PATH=str(bundle/'lib/qt6'),QT_QPA_PLATFORM='offscreen',
         XDG_CONFIG_HOME=str(root/'appdata/visual/config'),XDG_DATA_HOME=str(root/'appdata/visual/data'))
ffmpeg=bundle/'ffmpeg'
def run(command,**kwargs):
    subprocess.run([str(x) for x in command],check=True,stdin=subprocess.DEVNULL,**kwargs)
for name,source in [('a','testsrc2=size=960x540:rate=25:duration=4'),
                    ('b','smptehdbars=size=960x540:rate=25:duration=4')]:
    run([ffmpeg,'-v','error','-y','-f','lavfi','-i',source,'-c:v','ffv1',work/f'{name}.mkv'])
for strength in [0,60,100]:
    mlt=ET.Element('mlt',producer='tractor')
    ET.SubElement(mlt,'profile',frame_rate_num='25',frame_rate_den='1',width='960',height='540',
                  progressive='1',sample_aspect_num='1',sample_aspect_den='1',
                  display_aspect_num='16',display_aspect_den='9',colorspace='709')
    for name in ['a','b']:
        p=ET.SubElement(mlt,'producer',id=name,**{'in':'0','out':'74'})
        for key,value in [('mlt_service','avformat'),('resource',str(work/f'{name}.mkv')),('threads','1')]:
            ET.SubElement(p,'property',name=key).text=value
    t=ET.SubElement(mlt,'tractor',id='tractor',**{'in':'0','out':'74'})
    for name in ['a','b']:ET.SubElement(t,'track',producer=name)
    transition=ET.SubElement(t,'transition',**{'in':'0','out':'74'})
    for key,value in [('mlt_service','speedzoom_transition'),('a_track','0'),('b_track','1'),
                      ('zoom','8'),('switch_point','0.5'),('motion_blur',str(strength/100))]:
        ET.SubElement(transition,'property',name=key).text=value
    path=work/f'blur-{strength}.mlt';ET.ElementTree(mlt).write(path)
    with (work/f'blur-{strength}.log').open('wb') as log:
        run([bundle/'bin/melt',path,'-consumer',f'avformat:{work/f"blur-{strength}.mkv"}',
             'vcodec=ffv1','pix_fmt=bgra','an=1','real_time=-1','threads=1'],env=env,
             stdout=log,stderr=subprocess.STDOUT,timeout=90)
    run([ffmpeg,'-v','error','-y','-i',work/f'blur-{strength}.mkv','-c:v','libx264',
         '-crf','18','-pix_fmt','yuv420p',work/f'blur-{strength}.mp4'])
    run([ffmpeg,'-v','error','-y','-i',work/f'blur-{strength}.mkv','-vf',
         "select='eq(n,0)+eq(n,9)+eq(n,22)+eq(n,35)+eq(n,37)+eq(n,53)+eq(n,74)',scale=320:180,tile=7x1",
         '-frames:v','1',work/f'row-{strength}.png'])
run([ffmpeg,'-v','error','-y','-i',work/'row-0.png','-i',work/'row-60.png','-i',work/'row-100.png',
     '-filter_complex','vstack=inputs=3','-frames:v','1',work/'comparison.png'])
print(f'Visual review sequences and comparison: {work}')
