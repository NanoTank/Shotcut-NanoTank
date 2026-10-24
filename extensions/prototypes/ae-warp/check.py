#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Focused prototype checks; intentionally no application/full test matrix."""
import numpy as np
from reference import parameters,render,mirror_coordinate

assert parameters(0,0)==(1,0)
assert parameters(12,0)==(3,160)
assert parameters(13,1)==(.25,160)
assert parameters(25,1)==(1,0)
for clip,start,end in [(0,0,12),(1,13,25)]:
    scales=[parameters(t,clip)[0] for t in np.linspace(start,end,101)]
    assert all(a<=b for a,b in zip(scales,scales[1:]))
assert np.array_equal(mirror_coordinate(np.array([-1,0,7,8,9]),8),[0,0,7,7,6])
image=np.zeros((36,64,4),np.float32);image[12:24,25:40,0]=.5;image[12:24,25:40,3]=.5
saved=image.copy()
for order in ['transform-then-lens','lens-then-transform']:
    for n in [0,5,12,13,20,25]:
        result=render(image,n,360,True,24,order)
        assert not np.any(result[...,1:3]),'Transparent red has color fringe'
        assert np.all(result[...,0][result[...,3]>0]>=250)
        assert np.array_equal(image,saved),'Source mutated'
    for n in [0,25]:
        assert np.array_equal(render(image,n,360,True,24,order),render(image,n,0,False,1,order))
# Numerical quadrature convergence is a targeted sanity check, not visual approval.
errors=[]
for n in [10,12,13,15]:
    a=render(image,n,360,True,48,'transform-then-lens')
    b=render(image,n,360,True,96,'transform-then-lens')
    # Straight RGB is undefined at alpha=0; compare premultiplied visible color.
    def premult(value):
        value=value.astype(np.float64)
        value[...,:3]*=value[...,3:4]/255
        return value
    error=np.abs(premult(a)-premult(b));errors.append(float(error.max()))
    assert error.mean()<1 and error.max()<=4,(n,error.mean(),error.max())
print('PASS: asymmetric increasing scales, finite mirrored support, sharp endpoints, premultiplied alpha, immutable input')
print('48/96 sample maximum channel differences:',errors)
