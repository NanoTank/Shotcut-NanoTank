# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Slow scalar RGB reference for the spatial peak-transport export checks.
Input is the independently exported sharp P1 frame, not the native kernel.
"""
import math


def warp_reference(rgb, width, height, position, count, point, zoom, amount, fps):
    if position in (0, count-1) or count < 3 or zoom == 1 or amount == 0:
        return rgb
    peak = max(1, min(count-2, math.floor(point*(count-1)+.5)))
    zoom_in = position < peak
    half = amount * min(.45*fps, .25*(position if zoom_in else count-1-position))
    start, end = (0, peak) if zoom_in else (peak, count-1)
    start = max(start, min(position-half, end-2*half))
    def scale(t):
        return 1+(zoom-1)*(t/peak if t <= peak else (count-1-t)/(count-1-peak))**2
    span = abs(math.log(scale(start+2*half)/scale(start))) * (.9+1.8*amount)
    w, h = (width+1)//2, (height+1)//2
    seed = [max(rgb[(yy*width+xx)*3+c]
                for yy in range(y*2,min(y*2+2,height))
                for xx in range(x*2,min(x*2+2,width)))
            for y in range(h) for x in range(w) for c in range(3)]
    def sample(pixels, x, y, c):
        x, y = max(0,min(w-1,x)), max(0,min(h-1,y))
        x0,y0 = int(x),int(y);x1,y1 = min(w-1,x0+1),min(h-1,y0+1)
        fx,fy = x-x0,y-y0
        return sum(pixels[(yy*w+xx)*3+c]*weight for xx,yy,weight in
                   [(x0,y0,(1-fx)*(1-fy)),(x1,y0,fx*(1-fy)),
                    (x0,y1,(1-fx)*fy),(x1,y1,fx*fy)])
    passes = max(3,min(10,math.ceil(math.log2(1+span*max(width,height)/8))))
    pixels = seed[:]
    cx,cy = (width-2)/4 if width>1 else 0,(height-2)/4 if height>1 else 0
    for step in range(passes):
        distance = span*2**step/(2**passes-1)
        factor = math.exp(distance if zoom_in else -distance)
        attenuation = math.exp(-(1.6-.7*amount)*distance/span)
        result = pixels[:]
        for y in range(h):
            sy = cy+(y-cy)*factor
            for x in range(w):
                sx = cx+(x-cx)*factor
                if not (0 <= sx <= w-1 and 0 <= sy <= h-1):
                    continue
                for c in range(3):
                    i = (y*w+x)*3+c
                    result[i] = max(result[i], int(sample(pixels,sx,sy,c)*attenuation))
        pixels = result
    result = bytearray(rgb)
    phase = position/peak if zoom_in else (count-1-position)/(count-1-peak)
    dissolve = amount**.6 * phase**6
    radial = [0]+[(q/(1+5*span*q) if zoom_in else q**(1/(1+6*span)))
                  for q in (i/1024 for i in range(1,1025))]
    cx,cy = (width-1)/2,(height-1)/2
    for y in range(height):
        for x in range(width):
            sx,sy = x/2-.25 if width>1 else 0,y/2-.25 if height>1 else 0
            radius = max(abs(x-cx)/cx if width>1 else 0,abs(y-cy)/cy if height>1 else 0)
            at = min(1024,radius*1024);index = int(at)
            mapped = radial[index]
            if index<1024: mapped += (radial[index+1]-mapped)*(at-index)
            ratio = mapped/radius if radius else 0
            tx = (cx+(x-cx)*ratio)/2-.25 if width>1 else 0
            ty = (cy+(y-cy)*ratio)/2-.25 if height>1 else 0
            for c in range(3):
                trail = max(0,sample(pixels,sx,sy,c)-sample(seed,sx,sy,c))*math.sqrt(amount)/255
                i = (y*width+x)*3+c
                screen = rgb[i]+(255-rgb[i])*trail
                transported = sample(pixels,tx,ty,c)
                result[i] = min(255,math.floor(screen*(1-dissolve)+transported*dissolve+.5))
    return bytes(result)
