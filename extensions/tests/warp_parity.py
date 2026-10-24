#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Focused AE-v2 port check, including immutable approved PNGs and moving inputs."""
import json,subprocess,sys
from dataclasses import asdict
from pathlib import Path
import numpy as np
ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/'extensions/prototypes/ae-warp'))
from settings import PRESETS
from reference import render,decode,cut_for
out=ROOT/'build/ae-warp-native';out.mkdir(exist_ok=True)
exe=ROOT/'build/local/extensions/extension_warp_image'
module=ROOT/'build/local/extensions'
ffmpeg=Path('/usr/bin/ffmpeg')
report=[]
def native(sources,settings,name):
    count,h,w,_=sources[0].shape
    paths=[out/f'{name}-{side}.rgba' for side in ('a','b','native')]
    for p,data in zip(paths,sources):p.write_bytes(data.tobytes())
    args=[str(exe),str(module),str(w),str(h),str(count),*map(str,paths)]
    args += ['warp_'+k+'='+str(v) for k,v in asdict(settings).items() if k not in ('switch','tile_extent')]
    args += ['switch_point='+str(settings.switch)]
    subprocess.run(args,check=True)
    result=np.fromfile(paths[2],np.uint8).reshape(count,h,w,4)
    for p in paths:p.unlink()
    return result
# Actual approved frames are never regenerated or overwritten.
sources=[decode(ffmpeg,ROOT/'build/ae-reference-analysis'/f'{name}-source.png',640,360) for name in ('road','lake')]
streams=[np.repeat(np.floor(src*255+.5).astype(np.uint8)[None],26,axis=0) for src in sources]
for name,s in PRESETS.items():
    result=native(streams,s,name)
    errors=[]
    for n in (0,2,6,11,12,13,14,19,23,25):
        approved=decode(ffmpeg,ROOT/'build/ae-warp-study-v2'/f'{name}-{n:02}.png',640,360)
        approved=np.floor(approved*255+.5).astype(np.uint8)
        error=np.abs(result[n].astype(int)-approved.astype(int))
        errors.append(int(error.max()))
        assert error.max()<=1,(name,n,error.max())
    raw=out/f'{name}.rgba';raw.write_bytes(result.tobytes())
    subprocess.run([str(ffmpeg),'-v','error','-y','-f','rawvideo','-pix_fmt','rgba','-s','640x360','-r','30','-i',str(raw),'-c:v','libx264','-crf','16','-pix_fmt','yuv420p',str(out/f'{name}.mp4')],check=True)
    raw.unlink()
    report.append(dict(case=name,approved_png_max_errors=errors))
    print('PASS approved PNGs',name,errors,flush=True)
# Spatially structured frame-varying source, translucent and hidden RGB included.
y,x=np.mgrid[:37,:65]
streams=[]
for side in range(2):
    stream=[]
    for n in range(26):
        image=np.stack([(x*17+n*7)%256,(y*23+n*11)%256,((x+y)*13+side*75)%256,np.where((x+y+n)%9==0,0,128+(x*3+y)%128)],axis=-1).astype(np.uint8)
        stream.append(image)
    streams.append(np.array(stream))
for name,s in [('moving-reference',PRESETS['reference']),('moving-custom',PRESETS['reference'].changed(a_start=.8,a_end=6,b_start=.2,b_end=1.2,warp=.7,blur=.6,switch=.25,edge='clamp'))]:
    result=native(streams,s,name);errors=[]
    for n in range(26):
        src=streams[int(n>=cut_for(s))][n].astype(np.float32)/255
        src[...,:3]*=src[...,3:4]
        expected=render(src,n,s.shutter_angle,True,48,'transform-then-lens',s)
        def visible(value):
            value=value.astype(np.float64)
            value[...,:3]*=value[...,3:4]/255
            return value
        difference=np.abs(visible(expected)-visible(result[n]))
        assert difference.max()<=1.01,(name,n,difference.max())
        errors.append(int(difference.max()))
    report.append(dict(case=name,max_error=max(errors)))
    print('PASS frame-varying alpha/snapshot/inputs',name,max(errors),flush=True)
(out/'parity.json').write_text(json.dumps(report,indent=2)+'\n')
html='''<!doctype html><meta charset="utf-8"><title>Native AE Warp v2</title>
<style>body{background:#222;color:#eee;font-family:sans-serif;max-width:1400px;margin:auto}video{width:48%}</style>
<h1>Native Integration: freigegebene Studie links / MLT rechts</h1>
<p>Gleiche Standbilder, 26 Frames bei 30 FPS. Native Pixelabweichung siehe parity.json.
Die native Integration ist noch separat visuell abzunehmen. Bewegte strukturierte RGBA-Quellen sind zusätzlich numerisch geprüft.</p>'''
for name in PRESETS:
    html+=f'<h2>{name}</h2><video controls loop src="../ae-warp-study-v2/{name}.mp4"></video> <video controls loop src="{name}.mp4"></video>'
html+='<p><a href="parity.json">Pixelvergleich</a></p>'
if (out/'moving-native.mp4').exists():
    html+='<h2>Bewegte Videodateien / nativer MLT-Export</h2><video controls loop src="moving-native.mp4"></video><p><a href="moving-parity.json">26-Frame-Pixelvergleich gegen Python</a></p>'
(out/'index.html').write_text(html)
print('Review:',out/'index.html',flush=True)
