#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Focused parameter/renderer checks, not the deferred native/CI matrix."""
import numpy as np
from reference import parameters,render,mirror_coordinate,cut_for
from settings import PRESETS,Settings

ref=PRESETS['reference']
assert parameters(3,0,ref)==(1,0)
assert parameters(13,0,ref)==(3,160) # virtual outgoing endpoint at the cut
assert parameters(12,1,ref)[0]==.25 # incoming key leads actual cut by one frame
assert parameters(25,1,ref)==(1,0)
# Independent observations read from the supplied tutorial, percentage tolerance.
for at,clip,expected in [(8,0,122.0),(13,1,56.8),(20,1,97.9)]:
    assert abs(parameters(at,clip,ref)[0]*100-expected)<.1
for clip,start,end in [(0,0,13),(1,12,25)]:
    scales=[parameters(t,clip,ref)[0] for t in np.linspace(start,end,101)]
    assert all(a<=b+1e-12 for a,b in zip(scales,scales[1:]))
assert np.array_equal(mirror_coordinate(np.array([-1,0,7,8,9]),8),[0,0,7,7,6])
# Four independent geometrical endpoints; no covert coupling of A and B.
changed=ref.changed(a_start=.8,a_end=7,b_start=.125,b_end=1.2)
assert parameters(3,0,changed)[0]==.8 and parameters(13,0,changed)[0]==7
assert parameters(12,1,changed)[0]==.125 and parameters(25,1,changed)[0]==1.2
for n in [5,12,13,20]:
    clip=int(n>=13)
    assert parameters(n,clip,ref.changed(blur=.6))==parameters(n,clip,ref)
    scale,fov=parameters(n,clip,ref.changed(warp=.6))
    assert scale==parameters(n,clip,ref)[0] and abs(fov-parameters(n,clip,ref)[1]*.6)<1e-10
assert parameters(8,0,ref.changed(curve_a=0))[0]>parameters(8,0,ref)[0]
for invalid in [dict(b_start=0),dict(blur=float('nan')),dict(fov=180),dict(curve_a=-1),dict(edge='unknown')]:
    try:ref.changed(**invalid)
    except ValueError:pass
    else:raise AssertionError('Invalid settings accepted')
image=np.zeros((36,64,4),np.float32);image[12:24,25:40,0]=.5;image[12:24,25:40,3]=.5
saved=image.copy()
for settings in [ref,PRESETS['extreme'],changed,ref.changed(switch=.25),ref.changed(switch=.75)]:
    cut=cut_for(settings)
    for n in [0,cut-1,cut,25]:
        result=render(image,n,settings.shutter_angle,True,24,'transform-then-lens',settings)
        assert not np.any(result[...,1:3]),'Transparent red has color fringe'
        assert np.all(result[...,0][result[...,3]>0]>=250)
        assert np.array_equal(image,saved),'Source mutated'
    for n in [0,25]:
        assert np.array_equal(render(image,n,settings.shutter_angle,True,24,'transform-then-lens',settings),
                              render(image,n,0,False,1,'transform-then-lens',settings))
# Primary controls need spatial structure: the alpha rectangle above becomes
# uniform red across the entire lens viewport and cannot distinguish blur.
# Keep that fixture for alpha checks; use opaque independent markers here.
y,x=np.mgrid[:36,:64]
image=np.ones((36,64,4),np.float32)
image[...,0]=(x%7)/6
image[...,1]=(y%5)/4
image[...,2]=((x+2*y)%11)/10
# Primary controls change the resulting image, not just metadata.
base=render(image,12,360,True,48,'transform-then-lens',ref)
assert not np.array_equal(base,render(image,12,360,True,48,'transform-then-lens',ref.changed(blur=0)))
assert not np.array_equal(base,render(image,12,360,True,48,'transform-then-lens',ref.changed(warp=0)))
errors=[]
for n in [10,12,13,15]:
    a=render(image,n,360,True,48,'transform-then-lens',ref)
    b=render(image,n,360,True,96,'transform-then-lens',ref)
    def premult(value):
        value=value.astype(np.float64);value[...,:3]*=value[...,3:4]/255;return value
    error=np.abs(premult(a)-premult(b));errors.append(float(error.max()))
    assert error.mean()<1 and error.max()<=4,(n,error.mean(),error.max())
print('PASS: observed tutorial scale values; independent A/B, blur, warp and curves; finite mirrored bounds; sharp endpoints; alpha/source immutability; 25/75 switch')
print('48/96 sample maximum visible channel differences:',errors)
