#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""One-point optical study of paused FOV0/FOV160 screenshots, not a full AE proof."""
import argparse,json,math
from pathlib import Path
import numpy as np
from reference import ROOT,decode,sample
import subprocess

parser=argparse.ArgumentParser()
parser.add_argument('--inputs',type=Path,default=Path('build/ae-reference-analysis'))
args=parser.parse_args();out=ROOT/args.inputs
w,h=640,360
before=decode(Path('/usr/bin/ffmpeg'),out/'lens-input.png',w,h)
after=decode(Path('/usr/bin/ffmpeg'),out/'lens-output.png',w,h)
y,x=np.mgrid[:h,:w].astype(np.float32);dx=x-(w-1)/2;dy=y-(h-1)/2;r=np.hypot(dx,dy)
mask=(r>30)&(x>5)&(x<w-5)&(y>5)&(y<h-5)
def evaluate(f):
    sr=f*np.arctan(r/f);ratio=np.divide(sr,r,out=np.ones_like(r),where=r>0)
    result=sample(before,(w-1)/2+dx*ratio,(h-1)/2+dy*ratio)
    return result,float(np.abs(result[...,:3]-after[...,:3])[mask].mean()*255)
rows=[]
for f in np.linspace(30,70,161):
    _,error=evaluate(f);rows.append(dict(focal=float(f),mae=error))
best=min(rows,key=lambda row:row['mae'])
original=w/2/math.tan(math.radians(80));_,old_error=evaluate(original)
result,_=evaluate(best['focal'])
subprocess.run(['ffmpeg','-v','error','-y','-f','rawvideo','-pix_fmt','rgba','-s','640x360','-i','-',
     '-frames:v','1',out/'lens-calibrated.png'],input=np.clip(np.floor(result*255+.5),0,255).astype(np.uint8).tobytes(),check=True)
report=dict(fov=160,width=w,height=h,fit=best,previous_model_mae=old_error,
            coefficient=best['focal']/original,mask='exclude center r<30 and outer 5 pixels',
            limitation='one recorded screenshot pair; not a validated Adobe formula for all FOVs',search=rows)
(out/'lens-fit.json').write_text(json.dumps(report,indent=2)+'\n')
print('Optical screenshot fit:',{k:v for k,v in report.items() if k!='search'})
