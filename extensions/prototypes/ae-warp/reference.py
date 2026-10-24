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


from settings import Settings,PRESETS,parameters as configured_parameters


def cut_for(settings, frames=FRAMES):
    return max(1,min(frames-2,int(math.floor(settings.switch*(frames-1)+.5))))


def parameters(frame,clip,settings=None,frames=FRAMES):
    return configured_parameters(frame,clip,settings or PRESETS['reference'],frames)


def mirror_coordinate(value, size):
    # Reflect at pixel edges, including duplicate border pixels, not wrap/black.
    reflected = np.mod(value + .5, 2*size)
    return np.clip(np.where(reflected < size, reflected, 2*size-reflected)-.5, 0, size-1)


def sample(image, x, y, edge="mirror"):
    h, w, _ = image.shape
    if edge == 'mirror':
        x = mirror_coordinate(x, w); y = mirror_coordinate(y, h)
    else:
        x = np.clip(x,0,w-1); y = np.clip(y,0,h-1)
    x0 = x.astype(np.int32); y0 = y.astype(np.int32)
    x1 = np.minimum(w-1,x0+1); y1 = np.minimum(h-1,y0+1)
    fx = (x-x0)[...,None]; fy = (y-y0)[...,None]
    return ((1-fy)*((1-fx)*image[y0,x0]+fx*image[y0,x1])
            +fy*((1-fx)*image[y1,x0]+fx*image[y1,x1]))


def lens_map(dx, dy, fov, width, calibration=1.0):
    # Focal-length-preserving inverse equidistant-fisheye -> rectilinear mapping.
    # Geometric optical model, NOT Adobe's undocumented Optics Compensation math.
    if fov == 0:
        return dx,dy
    focal = calibration*(width*.5)/math.tan(math.radians(fov)*.5)
    radius = np.hypot(dx,dy)
    mapped = focal*np.arctan(radius/focal)
    ratio = np.divide(mapped,radius,out=np.ones_like(radius),where=radius>0)
    return dx*ratio,dy*ratio


def pyramid(image, scale=.25):
    levels = [image]
    for _ in range(min(7,max(0,int(math.ceil(math.log2(1/min(1,scale))))))):
        prev = levels[-1];h,w,_ = prev.shape
        padded = np.pad(prev,((0,h%2),(0,w%2),(0,0)),mode='edge')
        levels.append((padded[::2,::2]+padded[1::2,::2]+padded[::2,1::2]+padded[1::2,1::2])*.25)
    return levels


def transform_sample(levels, dx, dy, scale, fov, order, settings=None):
    settings = settings or PRESETS["reference"]
    h,w,_ = levels[0].shape
    if order == 'transform-then-lens':
        xx,yy = lens_map(dx,dy,fov,w,settings.lens_calibration);xx=xx/scale;yy=yy/scale
    else:
        xx,yy = lens_map(dx/scale,dy/scale,fov,w,settings.lens_calibration)
    # Explicit 400% Motion Tile support, not unlimited hidden mirror extension.
    assert np.max(np.abs(xx)) <= settings.support*w/2+.01 and np.max(np.abs(yy)) <= settings.support*h/2+.01, 'Finite tile support exceeded'
    lod = max(0,min(len(levels)-1,math.log2(1/scale)))
    low = int(lod); high = min(len(levels)-1,low+1)
    def tap(level):
        target = levels[level];hh,ww,_ = target.shape
        return sample(target,(xx+w*.5)*ww/w-.5,(yy+h*.5)*hh/h-.5,settings.edge)
    result = tap(low)
    if high != low and lod-low>0:
        result = result*(1-lod+low)+tap(high)*(lod-low)
    return result


def render(image, frame, shutter, lens, samples, order, settings=None, frames=FRAMES):
    settings = (settings or PRESETS['reference']).validated()
    h,w,_ = image.shape
    y,x = np.mgrid[:h,:w].astype(np.float32)
    dx=x-(w-1)*.5;dy=y-(h-1)*.5
    cut=cut_for(settings,frames)
    clip = int(frame>=cut)
    _,fov = parameters(frame,clip,settings,frames)
    fov = fov if lens else 0
    angle = shutter*settings.blur
    if angle == 0 or frame in (0,frames-1):
        times=[float(frame)]
    else:
        # Continuous clip intervals: last A frame may integrate up to the cut,
        # but never reads B. Phase scales with the primary blur amount.
        first=frame+settings.shutter_phase*settings.blur/360
        last=first+angle/360
        lo=max(0 if clip==0 else cut,first)
        hi=min(cut if clip==0 else frames,last)
        if hi<=lo: times=[float(frame)]
        else: times=lo+(np.arange(samples)+.5)*(hi-lo)/samples
    levels=pyramid(image,min(settings.a_start,settings.a_end,settings.b_start,settings.b_end))
    total=np.zeros_like(image,dtype=np.float64)
    for at in times:
        scale,_=parameters(at,clip,settings,frames)
        total += transform_sample(levels,dx,dy,scale,fov,order,settings)
    total /= len(times)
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
    from study import main as study_main
    study_main()


if __name__ == '__main__':
    main()
