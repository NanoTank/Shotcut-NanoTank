# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Explicit prototype parameters; does not read or migrate Shotcut projects."""
from dataclasses import dataclass,asdict,replace
import math
import numpy as np


@dataclass(frozen=True)
class Settings:
    a_start: float = 1.0
    a_end: float = 3.0
    b_start: float = .25
    b_end: float = 1.0
    blur: float = 1.0
    warp: float = 1.0
    fov: float = 160.0
    curve_a: float = 1.0
    curve_b: float = 1.0
    shutter_angle: float = 360.0
    shutter_phase: float = -180.0
    edge: str = 'mirror'
    tile_extent: float = 0.0  # 0 = automatic finite support; no oversize image allocation.
    active_a: float = .4     # fraction of N-1, 10 frames for N=26
    active_b: float = .4
    b_lead: float = .1       # incoming animation starts 1/10 of phase before cut
    switch: float = .5
    lens_calibration: float = .6867574625  # one-point fit at FOV160, not proven Adobe formula

    def validated(self):
        for name,value in asdict(self).items():
            if name=='edge':
                if value not in ['mirror','clamp']:raise ValueError('edge must be mirror or clamp')
                continue
            if not isinstance(value,(int,float)) or not math.isfinite(value):raise ValueError(f'{name} must be finite')
        for name in ['a_start','a_end','b_start','b_end']:
            if not .01<=getattr(self,name)<=32:raise ValueError(f'{name}: .01..32')
        for name in ['blur','warp','curve_a','curve_b','b_lead']:
            if not 0<=getattr(self,name)<=1:raise ValueError(f'{name}: 0..1')
        if not 0<=self.fov<=175:raise ValueError('fov: 0..175 degrees')
        if not 0<=self.shutter_angle<=1440:raise ValueError('shutter_angle: 0..1440 degrees')
        if not -1440<=self.shutter_phase<=1440:raise ValueError('shutter_phase: -1440..1440 degrees')
        if not (self.tile_extent==0 or 1<=self.tile_extent<=128):raise ValueError('tile_extent: auto=0, otherwise up to 128x')
        if not 0<self.active_a<=1 or not 0<self.active_b<=1:raise ValueError('active fractions: >0..1')
        if not 0<self.switch<1:raise ValueError('switch: >0..<1')
        if not .1<=self.lens_calibration<=2:raise ValueError('lens_calibration: .1..2')
        return self

    @property
    def support(self):
        return self.tile_extent or max(1,1/min(self.a_start,self.a_end,self.b_start,self.b_end))

    def changed(self,**values):
        return replace(self,**values).validated()


PRESETS={
    'reference':Settings(),
    'extreme':Settings(a_end=8,b_start=.125,fov=174,shutter_angle=720,shutter_phase=-360),
    'gentle':Settings(a_end=1.8,b_start=.65,blur=.5,warp=.5,fov=140,curve_a=.65,curve_b=.65),
}


def sharp_progress(p,incoming):
    p=np.clip(p,0,1)
    # Reconstructed extreme Bezier time handles: incoming x=u^3,
    # outgoing x=1-(1-u)^3, both with y=3u^2-2u^3.
    if incoming:return 3*np.cbrt(p)**2-2*p
    q=1-p
    return 1-(3*np.cbrt(q)**2-2*q)


def parameters(frame,clip,settings,frames=26):
    cut=max(1,min(frames-2,int(math.floor(settings.switch*(frames-1)+.5))))
    span_a=min(cut,settings.active_a*(frames-1))
    span_b=min(frames-1-cut,settings.active_b*(frames-1))
    if clip==0:
        p=float(np.clip((frame-(cut-span_a))/span_a,0,1))
        shaped=(1-settings.curve_a)*p+settings.curve_a*float(sharp_progress(p,False))
        scale=settings.a_start+(settings.a_end-settings.a_start)*shaped
    else:
        lead=span_b*settings.b_lead
        p=float(np.clip((frame-(cut-lead))/(span_b+lead),0,1))
        shaped=(1-settings.curve_b)*p+settings.curve_b*float(sharp_progress(p,True))
        scale=settings.b_start+(settings.b_end-settings.b_start)*shaped
    # Lens keys stay tied to the cut, separately from the one-frame incoming lead.
    lens_progress=float(np.clip((frame-(cut-span_a))/span_a,0,1)) if clip==0 else float(np.clip((frame-cut)/span_b,0,1))
    smooth=3*lens_progress**2-2*lens_progress**3
    envelope=smooth if clip==0 else 1-smooth
    return float(scale),settings.fov*settings.warp*envelope
