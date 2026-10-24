#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Small configurable visual study. No native integration, CI, or AppImage build."""
import argparse,csv,json,subprocess,time,zipfile
from dataclasses import asdict
from pathlib import Path
import numpy as np
from reference import ROOT,FPS,FRAMES,cut_for,decode,parameters,render,run
from settings import PRESETS


def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--inputs',type=Path,default=Path('build/ae-reference-analysis'))
    parser.add_argument('--output',type=Path,default=Path('build/ae-warp-study-v2'))
    parser.add_argument('--presets',default='gentle,reference,extreme')
    parser.add_argument('--config',type=Path)
    parser.add_argument('--set',action='append',default=[],metavar='NAME=VALUE')
    parser.add_argument('--width',type=int,default=640)
    parser.add_argument('--samples',type=int,default=48)
    parser.add_argument('--frames',type=int,default=26)
    parser.add_argument('--ffmpeg',type=Path,default=Path('/usr/bin/ffmpeg'))
    args=parser.parse_args()
    if args.width<64 or args.width%32 or args.samples<1 or args.frames<3:
        parser.error('width must be >=64/multiple of32, samples>=1, frames>=3')
    inputs=ROOT/args.inputs;out=ROOT/args.output;out.mkdir(parents=True,exist_ok=True)
    w=args.width;h=w*9//16;ffmpeg=args.ffmpeg
    sources=[decode(ffmpeg,inputs/f'{name}-source.png',w,h) for name in ['road','lake']]
    profiles={name:PRESETS[name] for name in args.presets.split(',')}
    overrides=json.loads(args.config.read_text()) if args.config else {}
    for override in args.set:
        key,value=override.split('=',1)
        overrides[key]=value if key=='edge' else float(value)
    if overrides:
        if len(profiles)!=1:parser.error('--config/--set requires exactly one --presets entry')
        name=next(iter(profiles));profiles={'custom':profiles[name].changed(**overrides)}
    rows=[];start=time.monotonic()
    selected=sorted(set([0,2,args.frames//4,cut_for(next(iter(profiles.values())),args.frames)-2,
                         cut_for(next(iter(profiles.values())),args.frames)-1,
                         cut_for(next(iter(profiles.values())),args.frames),
                         cut_for(next(iter(profiles.values())),args.frames)+1,args.frames*3//4,args.frames-3,args.frames-1]))
    selected=[n for n in selected if 0<=n<args.frames]
    for name,settings in profiles.items():
        settings.validated();cut=cut_for(settings,args.frames)
        raw=out/f'{name}.rgba'
        saved={}
        with raw.open('wb') as stream:
            for n in range(args.frames):
                source=sources[int(n>=cut)]
                pixels=render(source,n,settings.shutter_angle,True,args.samples,'transform-then-lens',settings,args.frames)
                assert pixels.shape==(h,w,4) and np.all(pixels[...,3]==255)
                stream.write(pixels.tobytes())
                if n in selected:saved[n]=pixels
                scale,fov=parameters(n,int(n>=cut),settings,args.frames)
                rows.append(dict(preset=name,frame=n,seconds=n/FPS,clip='A' if n<cut else 'B',scale=scale,fov=fov))
        run([ffmpeg,'-v','error','-y','-f','rawvideo','-pix_fmt','rgba','-s',f'{w}x{h}',
             '-r',str(FPS),'-i',raw,'-c:v','libx264','-crf','16','-pix_fmt','yuv420p',out/f'{name}.mp4'])
        for n,pixels in saved.items():
            subprocess.run([str(ffmpeg),'-v','error','-y','-f','rawvideo','-pix_fmt','rgba','-s',f'{w}x{h}',
                            '-i','-','-frames:v','1',str(out/f'{name}-{n:02d}.png')],input=pixels.tobytes(),check=True)
        # Only endpoint/finite-buffer checks in this stage; no complete test matrix.
        for n in [0,args.frames-1]:
            sharp=render(sources[int(n>=cut)],n,0,False,1,'transform-then-lens',settings,args.frames)
            assert np.array_equal(saved[n],sharp),'Configured endpoint is not sharp'
        raw.unlink()
        (out/f'{name}.json').write_text(json.dumps(asdict(settings),indent=2)+'\n')
        print('PASS: configured endpoints, opaque alpha and finite tile support:',name,flush=True)
    names=list(profiles)
    if len(names)>1:
        command=[ffmpeg,'-v','error','-y']
        for name in names:command+=['-i',out/f'{name}.mp4']
        run(command+['-filter_complex',f'hstack=inputs={len(names)}','-c:v','libx264','-crf','16',out/'presets.mp4'])
        run([ffmpeg,'-v','error','-y','-stream_loop','4','-i',out/'presets.mp4','-c','copy',out/'presets-loop.mp4'])
    if (inputs/'reference-transition.mp4').exists() and 'reference' in profiles:
        run([ffmpeg,'-v','error','-y','-i',inputs/'reference-transition.mp4','-i',out/'reference.mp4',
             '-filter_complex',f'[0:v]scale={w}:{h}[a];[a][1:v]hstack=inputs=2','-c:v','libx264','-crf','16',out/'original-vs-prototype.mp4'])
        run([ffmpeg,'-v','error','-y','-stream_loop','4','-i',out/'original-vs-prototype.mp4','-c','copy',out/'original-vs-prototype-loop.mp4'])
    with (out/'parameters.csv').open('w',newline='') as stream:
        writer=csv.DictWriter(stream,fieldnames=list(rows[0]));writer.writeheader();writer.writerows(rows)
    report=dict(fps=FPS,frames=args.frames,width=w,height=h,samples=args.samples,
                elapsed_seconds=time.monotonic()-start,settings={k:asdict(v) for k,v in profiles.items()},
                source='user-provided tutorial viewport stills, not original source clips',
                reference='local tutorial inspected; optical fit validated only on one FOV160 screenshot pair',
                limitations=['source footage moves in original; prototype uses static source views from earlier times',
                             'reference excerpt alignment approximate','Transform shutter phase not exposed in video',
                             'lens model not proven identical to Adobe for all FOVs'],native_integration=False,full_ci_started=False)
    (out/'manifest.json').write_text(json.dumps(report,indent=2)+'\n')
    html=['<!doctype html><meta charset="utf-8"><title>Parametrischer AE-Warp-Prototyp</title>',
          '<style>body{background:#222;color:#eee;font-family:sans-serif;max-width:1500px;margin:auto}video{width:100%}img{width:30vw}td{text-align:center}a{color:#8cf}input{width:8em}label{display:inline-block;margin:.4em}</style>',
          '<h1>AE-Warp: parametrischer Prototyp, noch nicht freigegeben</h1>',
          '<p>Originalvideo lokal geprüft. Skalierungswerte, Bezier-Timing, Ebenenreihenfolge und Lens-Optionen dokumentiert. Keine native Integration/CI.</p>',
          '<p>Keine Max-/Screen-Streaks, kein A/B-Blend. Alle sichtbaren Trails entstehen aus transformierten Quellbild-Samples.</p>',
          '<h2>Presets: '+ ' / '.join(names)+'</h2>']
    if len(names)>1:html+=['<video controls loop src="presets-loop.mp4"></video>']
    if (out/'original-vs-prototype-loop.mp4').exists():
        html+=['<h2>Tutorial links / Prototyp rechts</h2><video controls loop src="original-vs-prototype-loop.mp4"></video>',
               '<p>Gleiche Motive, aber Screenshot-Quellen zu anderen Footage-Zeitpunkten; Original bewegt sich, Prototyp statisch. Ausrichtung des Ausschnitts näherungsweise. Kein Pixelgleichheitsnachweis der gesamten Transition.</p>']
    html+=['<h2>Einzelbilder</h2>','<table><tr><th>Frame</th>'+''.join(f'<th>{name}</th>' for name in names)+'</tr>']
    for n in selected:html+= [f'<tr><td>{n}</td>'+''.join(f'<td><a href="{name}-{n:02d}.png"><img src="{name}-{n:02d}.png"></a></td>' for name in names)+'</tr>']
    html+=['</table><h2>Reglerentwurf / Konfiguration</h2>',
           '<p>Nur Entwicklungsprototyp: Werte sind stufenlos konfigurierbar. Die Vorschau oben ist vorgerendert; neue Werte werden per JSON/CLI gerendert. Die spätere Bedienung gehört vollständig in Shotcuts normale Übergangseigenschaften.</p>',
           '<div id="controls"></div><button onclick="save()">Konfiguration als JSON speichern</button>',
           '<pre>python3 extensions/prototypes/ae-warp/study.py --presets reference --config settings.json --output build/ae-warp-custom</pre>',
           '<p>Presets setzen echte Parameterwerte. Legacy-zoom und motion_blur werden nicht umgedeutet. Dauer kommt weiter aus der Clipüberlappung. Kein Crossfade vor P3.</p>',
           '<script>const values='+json.dumps(asdict(PRESETS['reference']))+';',
           '''const container=document.getElementById('controls');
           for(const [key,value] of Object.entries(values)){
             const label=document.createElement('label');label.textContent=key+' ';
             const input=document.createElement('input');input.type=typeof value==='number'?'number':'text';input.step='any';input.value=value;
             input.onchange=()=>values[key]=input.type==='number'?Number(input.value):input.value;label.append(input);container.append(label);
           }
           function save(){const blob=new Blob([JSON.stringify(values,null,2)],{type:'application/json'});const a=document.createElement('a');a.href=URL.createObjectURL(blob);a.download='settings.json';a.click();URL.revokeObjectURL(a.href);}
           </script>''']
    (out/'index.html').write_text('\n'.join(html))
    with zipfile.ZipFile(out/'review-bundle.zip','w',zipfile.ZIP_DEFLATED) as archive:
        for path in sorted(out.iterdir()):
            if path.suffix in ['.html','.mp4','.png','.csv','.json']:archive.write(path,path.name)
    print('Review:',out/'index.html','wall seconds',report['elapsed_seconds'],flush=True)


if __name__=='__main__':main()
