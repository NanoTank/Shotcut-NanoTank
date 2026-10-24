#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Offline visual study, NOT a Shotcut/MLT implementation or an AE-equivalence claim.
No peak pooling, screen blend, streak layer, radial advection or A/B crossfade.
"""
import argparse
import csv
import json
import math
import subprocess
import time
from pathlib import Path
import numpy as np

ROOT = Path(__file__).resolve().parents[3]
FPS, FRAMES, CUT = 30, 26, 13


def parameters(frame, clip):
    # Provisional fourth-order speed ramp; actual AE graph not supplied.
    if clip == 0:
        p = np.clip((frame - 2) / 10, 0, 1)
        return float(1 + 2*p**4), float(160*p*p)
    p = np.clip((frame - 13) / 10, 0, 1)
    return float(.25 + .75*(1-(1-p)**4)), float(160*(1-p)**2)


def mirror_coordinate(value, size):
    # Reflect at pixel edges, including duplicate border pixels, not wrap/black.
    reflected = np.mod(value + .5, 2*size)
    return np.clip(np.where(reflected < size, reflected, 2*size-reflected)-.5, 0, size-1)


def sample(image, x, y):
    h, w, _ = image.shape
    x = mirror_coordinate(x, w); y = mirror_coordinate(y, h)
    x0 = x.astype(np.int32); y0 = y.astype(np.int32)
    x1 = np.minimum(w-1,x0+1); y1 = np.minimum(h-1,y0+1)
    fx = (x-x0)[...,None]; fy = (y-y0)[...,None]
    return ((1-fy)*((1-fx)*image[y0,x0]+fx*image[y0,x1])
            +fy*((1-fx)*image[y1,x0]+fx*image[y1,x1]))


def lens_map(dx, dy, fov, width):
    # Focal-length-preserving inverse equidistant-fisheye -> rectilinear mapping.
    # Geometric optical model, NOT Adobe's undocumented Optics Compensation math.
    if fov == 0:
        return dx,dy
    focal = (width*.5)/math.tan(math.radians(fov)*.5)
    radius = np.hypot(dx,dy)
    mapped = focal*np.arctan(radius/focal)
    ratio = np.divide(mapped,radius,out=np.ones_like(radius),where=radius>0)
    return dx*ratio,dy*ratio


def pyramid(image):
    levels = [image]
    for _ in range(2):
        prev = levels[-1];h,w,_ = prev.shape
        padded = np.pad(prev,((0,h%2),(0,w%2),(0,0)),mode='edge')
        levels.append((padded[::2,::2]+padded[1::2,::2]+padded[::2,1::2]+padded[1::2,1::2])*.25)
    return levels


def transform_sample(levels, dx, dy, scale, fov, order):
    h,w,_ = levels[0].shape
    if order == 'transform-then-lens':
        xx,yy = lens_map(dx,dy,fov,w);xx=xx/scale;yy=yy/scale
    else:
        xx,yy = lens_map(dx/scale,dy/scale,fov,w)
    # Explicit 400% Motion Tile support, not unlimited hidden mirror extension.
    assert np.max(np.abs(xx)) <= 2*w+.01 and np.max(np.abs(yy)) <= 2*h+.01, '400% tile exceeded'
    lod = max(0,min(2,math.log2(1/scale)))
    low = int(lod); high = min(2,low+1)
    def tap(level):
        target = levels[level];hh,ww,_ = target.shape
        return sample(target,(xx+w*.5)*ww/w-.5,(yy+h*.5)*hh/h-.5)
    result = tap(low)
    if high != low and lod-low>0:
        result = result*(1-lod+low)+tap(high)*(lod-low)
    return result


def render(image, frame, shutter, lens, samples, order):
    h,w,_ = image.shape
    y,x = np.mgrid[:h,:w].astype(np.float32)
    dx=x-(w-1)*.5;dy=y-(h-1)*.5
    clip = int(frame>=CUT)
    _,fov = parameters(frame,clip)
    fov = fov if lens else 0
    if shutter == 0:
        times=[float(frame)]
    else:
        lo=max(0 if clip==0 else CUT,frame-shutter/720)
        hi=min(CUT-1 if clip==0 else FRAMES-1,frame+shutter/720)
        times=lo+(np.arange(samples)+.5)*(hi-lo)/samples
    levels=pyramid(image)
    total=np.zeros_like(image,dtype=np.float64)
    for at in times:
        scale,_=parameters(at,clip)
        total += transform_sample(levels,dx,dy,scale,fov,order)
    total /= len(times)
    # Inputs/working buffers are premultiplied RGBA; output is straight RGBA.
    alpha=total[...,3:4]
    rgb=np.divide(total[...,:3],alpha,out=np.zeros_like(total[...,:3]),where=alpha>0)
    return np.clip(np.floor(np.concatenate((rgb,alpha),axis=2)*255+.5),0,255).astype(np.uint8)


def run(args, **kwargs):
    return subprocess.run([str(x) for x in args],check=True,stdin=subprocess.DEVNULL,**kwargs)


def decode(ffmpeg,path,w,h):
    raw=subprocess.check_output([str(ffmpeg),'-v','error','-i',str(path),'-vf',f'scale={w}:{h}',
                                 '-frames:v','1','-pix_fmt','rgba','-f','rawvideo','-'])
    image=np.frombuffer(raw,np.uint8).reshape(h,w,4).astype(np.float32)/255
    image[...,:3]*=image[...,3:4]
    return image


def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--ffmpeg',type=Path,default=Path('build/p2-final-package/squashfs-root/usr/bin/ffmpeg'))
    parser.add_argument('--inputs',type=Path,default=Path('build/p2-dissolve-final-visual'))
    parser.add_argument('--output',type=Path,default=Path('build/ae-warp-prototype'))
    parser.add_argument('--width',type=int,default=640)
    parser.add_argument('--samples',type=int,default=48)
    args=parser.parse_args()
    w=args.width;h=w*9//16;out=ROOT/args.output;out.mkdir(parents=True,exist_ok=True)
    ffmpeg=(ROOT/args.ffmpeg).resolve();inputs=ROOT/args.inputs
    start=time.monotonic()
    measurements=[]
    for scene,paths in [('card',[inputs/'a.ppm',inputs/'b.ppm']),
                        ('photo',[inputs/'photographic/a.mkv',inputs/'photographic/b.mkv'])]:
        directory=out/scene;directory.mkdir(exist_ok=True)
        sources=[decode(ffmpeg,p,w,h) for p in paths]
        variants=[('geometry',0,False,'transform-then-lens'),
                  ('transform360',360,False,'transform-then-lens'),
                  ('lens360',360,True,'transform-then-lens'),
                  ('lens-before-transform360',360,True,'lens-then-transform')]
        for name,shutter,lens,order in variants:
            raw=directory/f'{name}.rgba'
            with raw.open('wb') as stream:
                for n in range(FRAMES):
                    image=render(sources[int(n>=CUT)],n,shutter,lens,args.samples,order)
                    assert image.shape==(h,w,4) and np.all(image[...,3]==255)
                    stream.write(image.tobytes())
            run([ffmpeg,'-v','error','-y','-f','rawvideo','-pix_fmt','rgba','-s',f'{w}x{h}',
                 '-r',str(FPS),'-i',raw,'-c:v','libx264','-crf','16','-pix_fmt','yuv420p',directory/f'{name}.mp4'])
            for n in [0,2,5,8,10,11,12,13,14,15,17,20,23,25]:
                run([ffmpeg,'-v','error','-y','-f','rawvideo','-pix_fmt','rgba','-s',f'{w}x{h}',
                     '-i',raw,'-vf',f'select=eq(n\\,{n})','-frames:v','1',directory/f'{name}-{n:02d}.png'])
            # Sharp endpoints are required even with the shutter active.
            data=np.memmap(raw,dtype=np.uint8,mode='r',shape=(FRAMES,h,w,4))
            for n in [0,25]:
                reference=render(sources[int(n>=CUT)],n,0,False,1,order)
                assert np.array_equal(data[n],reference),'Endpoint is not sharp/identity'
            del data
            print('PASS endpoints/alpha/tile bounds:',scene,name,flush=True)
        for n in range(FRAMES):
            scale,fov=parameters(n,int(n>=CUT))
            measurements.append(dict(scene=scene,frame=n,seconds=n/FPS,clip='A' if n<CUT else 'B',scale=scale,fov=fov))
        for names,target in [(['geometry','transform360','lens360'],'ablations'),
                              (['lens360','lens-before-transform360'],'effect-order')]:
            cmd=[ffmpeg,'-v','error','-y']
            for name in names:cmd+=['-i',directory/f'{name}.mp4']
            cmd+=['-filter_complex',f'hstack=inputs={len(names)}','-c:v','libx264','-crf','16',directory/f'{target}.mp4']
            run(cmd)
            run([ffmpeg,'-v','error','-y','-stream_loop','4','-i',directory/f'{target}.mp4','-c','copy',directory/f'{target}-loop.mp4'])
        html=['<!doctype html><meta charset="utf-8"><title>AE warp prototype — unapproved</title>',
              '<style>body{background:#222;color:#eee;font-family:sans-serif}img{width:23vw}td{text-align:center}</style>',
              f'<h1>{scene}: 26 frames / 30 FPS / 0.867 s / hard cut at 13</h1>',
              '<p>Offline prototype. Optical projection and speed graph provisional; not a verified AE match.</p>',
              '<p>A:100→300%, B:25→100%. Mirror tile400%. Shutter360° = 1 frame; truncated at clip cut.</p>',
              '<video controls loop width="1200" src="ablations-loop.mp4"></video>',
              '<p>Left: scaling+tile; center: +Transform shutter; right: +lens after Transform.</p>',
              '<video controls loop width="1000" src="effect-order-loop.mp4"></video>',
              '<p>Effect order study: lens after Transform / lens before Transform.</p>',
              '<table><tr><th>Frame</th><th>Scale+tile</th><th>+shutter360°</th><th>+lens after</th><th>lens before</th></tr>']
        for n in [0,2,5,8,10,11,12,13,14,15,17,20,23,25]:
            html.append(f'<tr><td>{n}</td>'+''.join(f'<td><img src="{name}-{n:02d}.png"></td>' for name,_,_,_ in variants)+'</tr>')
        html.append('</table>');(directory/'review.html').write_text('\n'.join(html))
        # Native raw frame files are intermediate scratch, not review assets.
        for raw in directory.glob('*.rgba'):raw.unlink()
    with (out/'parameters.csv').open('w',newline='') as stream:
        writer=csv.DictWriter(stream,fieldnames=list(measurements[0]));writer.writeheader();writer.writerows(measurements)
    report=dict(fps=FPS,frames=FRAMES,cut=CUT,samples=args.samples,width=w,height=h,
                elapsed_seconds=time.monotonic()-start,reference_video_confirmed=False,
                assumptions=['quartic speed ramp','centered shutter, truncate at clip boundary',
                             'static FOV per output frame (Transform blur only)','focal-preserving inverse equidistant optical model',
                             'horizontal FOV; lens order supplied as two explicit studies'],
                native_code_modified=False,full_ci_started=False)
    (out/'manifest.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report),flush=True)


if __name__=='__main__':
    main()
