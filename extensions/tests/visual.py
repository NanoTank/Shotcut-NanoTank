#!/usr/bin/python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Generate reproducible P2 visual review sequences; never touches application settings.
Rows of comparison.png: blur 0/60/100%; 3 seconds, zoom 8x, peak 50%.
This supports visual inspection; it is not an automatic perceptual acceptance test.
"""
import argparse
import csv
import math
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
# A high-contrast landmark has an objectively trackable zoomed core. A second
# card mirrors the geometry and changes colors, exposing the actual A/B cut.
width,height=960,540
for name in ['a','b']:
    data=bytearray()
    for y in range(height):
        for x in range(width):
            xx=x if name=='a' else width-1-x
            radius=math.hypot(xx-479.5,y-269.5)
            color=(12,16,22)
            if xx%40<2 or y%40<2: color=(30,42,55)
            if any(abs(radius-r)<2 for r in [20,60,100,160,220]):color=(20,160,230)
            if abs(xx-479.5)<2 or abs(y-269.5)<2:color=(30,70,150)
            if 576<=xx<=584 and 130<=y<=410:color=(255,255,255)
            if 350<=xx<=365 and 185<=y<=220:color=(230,40,100)
            if 440<=xx<=500 and 310<=y<=320:color=(240,180,20)
            if name=='b':color=(color[2],color[0],color[1])
            data.extend(color)
    ppm=work/f'{name}.ppm';ppm.write_bytes(b'P6\n960 540\n255\n'+data)
    run([ffmpeg,'-v','error','-y','-loop','1','-i',ppm,'-t','4','-r','25',
         '-c:v','ffv1','-pix_fmt','bgra',work/f'{name}.mkv'])
centers={}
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
    # Save every frame in the first quarter, not just a few peak screenshots.
    run([ffmpeg,'-v','error','-y','-i',work/f'blur-{strength}.mkv','-frames:v','19',
         '-start_number','0',work/f'early-{strength}-%02d.png'])
    process=subprocess.Popen([str(ffmpeg),'-v','error','-i',str(work/f'blur-{strength}.mkv'),
                              '-frames:v','19','-pix_fmt','rgb24','-f','rawvideo','-'],stdout=subprocess.PIPE)
    positions=[]
    for frame in range(19):
        pixels=process.stdout.read(width*height*3)
        assert len(pixels)==width*height*3, 'Early comparison frame missing'
        levels=[min(pixels[(height//2*width+x)*3:(height//2*width+x)*3+3])
                for x in range(width//2+50,width)]
        # Track the brightest current white core while the whole image starts
        # dissolving. A half-intensity contour intentionally includes long tails.
        threshold=max(levels)-1
        marks=[x for x,level in zip(range(width//2+50,width),levels) if level>=threshold]
        assert marks, f'Current landmark disappeared: {strength=} {frame=}'
        positions.append(sum(marks)/len(marks))
    process.stdout.close();assert process.wait(timeout=30)==0
    centers[strength]=positions
    early_select='+'.join(f'eq(n,{n})' for n in [0,3,6,9,12,15,18])
    run([ffmpeg,'-v','error','-y','-i',work/f'blur-{strength}.mkv','-vf',
         f"select='{early_select}',scale=320:180,tile=7x1",'-frames:v','1',work/f'early-row-{strength}.png'])
run([ffmpeg,'-v','error','-y','-i',work/'row-0.png','-i',work/'row-60.png','-i',work/'row-100.png',
     '-filter_complex','vstack=inputs=3','-frames:v','1',work/'comparison.png'])
print(f'Visual review sequences and comparison: {work}')

run([ffmpeg,'-v','error','-y','-i',work/'early-row-0.png','-i',work/'early-row-60.png',
     '-i',work/'early-row-100.png','-filter_complex','vstack=inputs=3','-frames:v','1',work/'early-comparison.png'])
with (work/'early-tracking.csv').open('w',newline='') as report:
    writer=csv.writer(report);writer.writerow(['frame','seconds','P1_scale','center_0','center_60','center_100','error_60','error_100'])
    for n in range(19):
        writer.writerow([n,n/25,1+7*(n/37)**2,centers[0][n],centers[60][n],centers[100][n],
                         centers[60][n]-centers[0][n],centers[100][n]-centers[0][n]])
html=['<!doctype html><meta charset="utf-8"><title>SpeedZoom early zoom review</title>',
      '<style>body{font-family:sans-serif;background:#222;color:white}td img{width:30vw}th,td{text-align:center}</style>',
      '<h1>3 seconds / 8x / switch 50%: every frame of the first 25%</h1>',
      '<p>Columns: P1 (blur 0), blur 60, blur 100. White landmark core tracked at its brightest plateau (the image dissolves toward the peak).</p>',
      '<table><tr><th>Frame / P1 zoom</th><th>0%</th><th>60%</th><th>100%</th></tr>']
for n in range(19):
    html.append(f'<tr><td>{n} / {1+7*(n/37)**2:.4f}x</td>'+''.join(
        f'<td><img src="early-{strength}-{n:02d}.png"></td>' for strength in [0,60,100])+'</tr>')
html.append('</table>');(work/'early-review.html').write_text('\n'.join(html))
for strength in [60,100]:
    assert all(abs(a-b)<=2 for a,b in zip(centers[0],centers[strength])), 'Visible zoom core lags P1'
    assert all(b>=a for a,b in zip(centers[strength],centers[strength][1:])), 'Visible zoom core regresses'
    assert centers[strength][-1]-centers[strength][0]>150, 'Missing early zoom progress'
print('PASS: all 19 early frames, blur 60/100 current landmark core tracks P1 within 2 pixels')

# Real photographs, not generated/painted light rays. Keep the synthetic marker
# as a separate geometric regression; real material is for perceptual review.
run(['python3',root/'extensions/tests/prepare-visual.py'])
photo=work/'photographic';photo.mkdir(exist_ok=True)
for name,source,filters in [
    ('a','vegas.jpg','scale=960:1440,crop=960:540:0:480'),
    ('b','launch.jpg','crop=320:180:332:20,scale=960:540')]:
    run([ffmpeg,'-v','error','-y','-loop','1','-i',root/'build/visual-assets'/source,
         '-vf',filters,'-t','3','-r','25','-c:v','ffv1','-pix_fmt','bgra',photo/f'{name}.mkv'])
for strength in [0,60,100]:
    tree=ET.parse(work/f'blur-{strength}.mlt')
    for p in tree.findall(".//producer/property[@name='resource']"):
        p.text=str(photo/Path(p.text).name)
    path=photo/f'blur-{strength}.mlt';tree.write(path)
    with (photo/f'blur-{strength}.log').open('wb') as log:
        run([bundle/'bin/melt',path,'-consumer',f'avformat:{photo/f"blur-{strength}.mkv"}',
             'vcodec=ffv1','pix_fmt=bgra','an=1','real_time=-1','threads=1'],env=env,
             stdout=log,stderr=subprocess.STDOUT,timeout=120)
    run([ffmpeg,'-v','error','-y','-i',photo/f'blur-{strength}.mkv','-c:v','libx264',
         '-crf','18','-pix_fmt','yuv420p',photo/f'blur-{strength}.mp4'])
    for n in [0,9,18,30,36,37,44,55,74]:
        run([ffmpeg,'-v','error','-y','-i',photo/f'blur-{strength}.mkv','-vf',
             f'select=eq(n\\,{n})','-frames:v','1',photo/f'frame-{strength}-{n:02d}.png'])
    run([ffmpeg,'-v','error','-y','-i',photo/f'blur-{strength}.mkv','-vf',
         "select='eq(n,9)+eq(n,18)+eq(n,36)+eq(n,37)+eq(n,44)',scale=480:270,tile=5x1",
         '-frames:v','1',photo/f'row-{strength}.png'])
run([ffmpeg,'-v','error','-y','-i',photo/'row-0.png','-i',photo/'row-60.png',
     '-i',photo/'row-100.png','-filter_complex','vstack=inputs=3','-frames:v','1',photo/'comparison.png'])
run([ffmpeg,'-v','error','-y','-i',photo/'blur-0.mkv','-i',photo/'blur-60.mkv',
     '-i',photo/'blur-100.mkv','-filter_complex',
     '[0:v]scale=480:270[a];[1:v]scale=480:270[b];[2:v]scale=480:270[c];[a][b][c]hstack=inputs=3',
     '-c:v','libx264','-crf','18','-pix_fmt','yuv420p',photo/'comparison.mp4'])
import json
media=json.loads((root/'extensions/tests/visual-media.json').read_text())
html=['<!doctype html><meta charset="utf-8"><title>Photographic radial streak review</title>',
      '<style>body{background:#222;color:white;font-family:sans-serif}img{width:30vw}td{text-align:center}</style>',
      '<h1>Real photos: 3 seconds / 8x / switch 50%</h1>',
      '<p>Columns 0 / 60 / 100%. No crossfade. Actual photo content generates the streaks.</p>',
      '<video controls width="960" src="comparison.mp4"></video><table>']
for n in [0,9,18,30,36,37,44,55,74]:
    html.append(f'<tr><th>Frame {n}</th>'+''.join(f'<td><img src="frame-{s}-{n:02d}.png"></td>' for s in [0,60,100])+'</tr>')
html.append('</table><h2>Photographic source credits</h2>')
for entry in media:
    html.append(f'<p><a href="{entry["source"]}">{entry["credit"]}</a></p>')
html.append('<p>Test crops/scales and transition processing by NanoTank. No NASA endorsement.</p>')
(photo/'review.html').write_text('\n'.join(html))
print(f'Photographic peak/direction review: {photo}/review.html')
