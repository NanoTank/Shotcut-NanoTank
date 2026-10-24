#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Four small baseline renders, not the CI/AppImage validation matrix."""
import argparse
import os
from pathlib import Path
import subprocess
import xml.etree.ElementTree as ET
from reference import ROOT,FPS,FRAMES

parser=argparse.ArgumentParser()
parser.add_argument('--bundle',type=Path,default=Path('build/p2-final-package/squashfs-root/usr/bin'))
parser.add_argument('--output',type=Path,default=Path('build/ae-warp-prototype'))
parser.add_argument('--inputs',type=Path,default=Path('build/p2-dissolve-final-visual'))
args=parser.parse_args();bundle=(ROOT/args.bundle).resolve();out=ROOT/args.output;inputs=ROOT/args.inputs
ffmpeg=bundle/'ffmpeg'
env=dict(os.environ,MLT_REPOSITORY=str(bundle/'lib/mlt-7'),MLT_DATA=str(bundle/'share/mlt-7'),
         MLT_PROFILES_PATH=str(bundle/'share/mlt-7/profiles'),LD_LIBRARY_PATH=str(bundle/'lib'),
         QT_PLUGIN_PATH=str(bundle/'lib/qt6'),QT_QPA_PLATFORM='offscreen',
         XDG_CONFIG_HOME=str(ROOT/'appdata/ae-prototype/config'),XDG_DATA_HOME=str(ROOT/'appdata/ae-prototype/data'))

def run(command,**kwargs):
    subprocess.run([str(x) for x in command],stdin=subprocess.DEVNULL,check=True,**kwargs)

for scene in ['card','photo']:
    directory=out/scene
    for name in ['a','b']:
        source=inputs/f'{name}.ppm' if scene=='card' else inputs/f'photographic/{name}.mkv'
        still=directory/f'input-{name}.png'
        run([ffmpeg,'-v','error','-y','-i',source,'-vf','scale=640:360','-frames:v','1',still])
        run([ffmpeg,'-v','error','-y','-loop','1','-i',still,'-frames:v',str(FRAMES),'-r',str(FPS),
             '-c:v','ffv1','-pix_fmt','bgra',directory/f'input-{name}.mkv'])
    for label,blur in [('p1',0),('previous-p2',1)]:
        graph=ET.Element('mlt',producer='tractor')
        ET.SubElement(graph,'profile',frame_rate_num=str(FPS),frame_rate_den='1',width='640',height='360',
                      progressive='1',sample_aspect_num='1',sample_aspect_den='1',display_aspect_num='16',display_aspect_den='9',colorspace='709')
        for name in ['a','b']:
            producer=ET.SubElement(graph,'producer',id=name,**{'in':'0','out':str(FRAMES-1)})
            for key,value in [('mlt_service','avformat'),('resource',str((directory/f'input-{name}.mkv').resolve())),('threads','1')]:
                ET.SubElement(producer,'property',name=key).text=value
        tractor=ET.SubElement(graph,'tractor',id='tractor',**{'in':'0','out':str(FRAMES-1)})
        for name in ['a','b']:ET.SubElement(tractor,'track',producer=name)
        transition=ET.SubElement(tractor,'transition',**{'in':'0','out':str(FRAMES-1)})
        for key,value in [('mlt_service','speedzoom_transition'),('a_track','0'),('b_track','1'),('zoom','3'),('switch_point','.5'),('motion_blur',str(blur))]:
            ET.SubElement(transition,'property',name=key).text=value
        path=directory/f'{label}.mlt';ET.ElementTree(graph).write(path)
        with (directory/f'{label}.log').open('wb') as log:
            run([bundle/'bin/melt',path,'-consumer',f'avformat:{directory/f"{label}.mkv"}',
                 'vcodec=ffv1','pix_fmt=bgra','an=1','real_time=-1','threads=1'],env=env,stdout=log,stderr=subprocess.STDOUT,timeout=60)
        run([ffmpeg,'-v','error','-y','-i',directory/f'{label}.mkv','-c:v','libx264','-crf','16',
             '-pix_fmt','yuv420p',directory/f'{label}.mp4'])
    names=['p1','previous-p2','lens360']
    command=[ffmpeg,'-v','error','-y']
    for name in names:command+=['-i',directory/f'{name}.mp4']
    run(command+['-filter_complex','hstack=inputs=3','-c:v','libx264','-crf','16',directory/'comparison.mp4'])
    run([ffmpeg,'-v','error','-y','-stream_loop','4','-i',directory/'comparison.mp4','-c','copy',directory/'comparison-loop.mp4'])
    for name in names:
        run([ffmpeg,'-v','error','-y','-i',directory/f'{name}.mp4','-vf',
             "select='eq(n,0)+eq(n,5)+eq(n,10)+eq(n,12)+eq(n,13)+eq(n,15)+eq(n,20)+eq(n,25)',scale=320:180,tile=8x1",
             '-frames:v','1',directory/f'contact-{name}.png'])
    run([ffmpeg,'-v','error','-y','-i',directory/'contact-p1.png','-i',directory/'contact-previous-p2.png',
         '-i',directory/'contact-lens360.png','-filter_complex','vstack=inputs=3','-frames:v','1',directory/'comparison.png'])
    page=directory/'review.html';html=page.read_text();html=html.replace('<table>',
        '<h2>P1 / previous P2 / new optical prototype</h2><video controls loop width="1200" src="comparison-loop.mp4"></video>'
        '<p>Same motifs, duration and cut. P1/old P2: 1→3→1. Prototype: A1→3, B0.25→1.</p><table>',1);page.write_text(html)
    print('PASS small native baseline renders and same-motif comparison:',scene,flush=True)

# A self-contained entry point and small review archive, never a CI artifact/release.
index=['<!doctype html><meta charset="utf-8"><title>SpeedZoom AE prototype</title>',
       '<style>body{background:#222;color:#eee;font-family:sans-serif;max-width:1400px;margin:auto}video{width:100%}a{color:#7bd}</style>',
       '<h1>SpeedZoom: AE-Effektketten-Prototyp — nicht freigegeben</h1>',
       '<p>26 Frames / 30 FPS / 0,867 Sekunden. Drei Spalten: P1 / bisheriges P2 / neuer Kandidat.</p>',
       '<p>Neue Geometrie: A100→300 %, B25→100 %. Shutter360°, Mirror Tile400 %, Lens-FOV bis160.</p>',
       '<p>Optisches Modell, Kurve, Phase und Reihenfolge sind vorläufig. Kein behaupteter Original-AE-Abgleich.</p>']
for scene,title in [('photo','Fotografische Motive'),('card','Testkarte')]:
    index += [f'<h2>{title}</h2>',f'<video controls loop src="{scene}/comparison-loop.mp4"></video>',
              f'<p><a href="{scene}/review.html">Einzelbilder, Stufenvergleich und Effektreihenfolge</a></p>']
index.append('<p>Keine native Integration und keine vollständige CI-/AppImage-Matrix vor NanoTanks visueller Freigabe.</p>')
import json
media=json.loads((ROOT/'extensions/tests/visual-media.json').read_text())
for entry in media:
    index.append(f'<p>Fotoquelle: <a href="{entry["source"]}">{entry["credit"]}</a></p>')
(out/'index.html').write_text('\n'.join(index))
import zipfile
with zipfile.ZipFile(out/'review-bundle.zip','w',zipfile.ZIP_DEFLATED) as archive:
    for path in sorted(out.rglob('*')):
        if path.suffix in ['.html','.mp4','.png','.csv','.json']:
            archive.write(path,path.relative_to(out))
    archive.write(Path(__file__).with_name('README.md'),'README.md')
print('Review entry point:',out/'index.html',flush=True)
