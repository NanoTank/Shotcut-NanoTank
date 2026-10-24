#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""One small decoded moving-video MLT graph, not the deferred export matrix."""
import json,os,subprocess,sys
from pathlib import Path
import xml.etree.ElementTree as ET
from dataclasses import asdict
import numpy as np
ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/'extensions/prototypes/ae-warp'))
from reference import render
from settings import PRESETS
out=ROOT/'build/ae-warp-native';out.mkdir(exist_ok=True)
w,h=160,90
for side in ('a','b'):
    filters='testsrc2=size=160x90:rate=30' if side=='a' else 'testsrc=size=160x90:rate=30'
    subprocess.run(['ffmpeg','-v','error','-y','-f','lavfi','-i',filters,'-frames:v','26','-c:v','ffv1','-pix_fmt','bgra',str(out/f'moving-{side}.mkv')],check=True)
mlt=ET.Element('mlt',producer='tractor')
ET.SubElement(mlt,'profile',frame_rate_num='30',frame_rate_den='1',width=str(w),height=str(h),progressive='1',sample_aspect_num='1',sample_aspect_den='1',display_aspect_num='16',display_aspect_den='9',colorspace='709')
for side in ('a','b'):
    p=ET.SubElement(mlt,'producer',id=side,**{'in':'0','out':'25'})
    for key,value in {'mlt_service':'avformat','resource':str(out/f'moving-{side}.mkv'),'threads':'1'}.items():ET.SubElement(p,'property',name=key).text=value
tractor=ET.SubElement(mlt,'tractor',id='tractor',**{'in':'0','out':'25'})
for side in ('a','b'):ET.SubElement(tractor,'track',producer=side,hide='audio')
t=ET.SubElement(tractor,'transition',**{'in':'0','out':'25'})
props=dict(a_track='0',b_track='1',mlt_service='speedzoom_transition',switch_point='.5',warp_style='ae-warp-v2',warp_preset='reference')
props.update({'warp_'+k:str(v) for k,v in asdict(PRESETS['reference']).items() if k not in ('switch','tile_extent')})
for key,value in props.items():ET.SubElement(t,'property',name=key).text=value
xml=out/'moving.mlt';ET.ElementTree(mlt).write(xml)
env=dict(os.environ,MLT_REPOSITORY=str(ROOT/'build/local/extensions/repository'),QT_QPA_PLATFORM='offscreen',XDG_CONFIG_HOME=str(ROOT/'appdata/warp-video/config'),XDG_DATA_HOME=str(ROOT/'appdata/warp-video/data'))
for key in ('LD_LIBRARY_PATH','QT_PLUGIN_PATH','QML2_IMPORT_PATH'):env.pop(key,None)
with (out/'moving-melt.log').open('wb') as log:
    subprocess.run(['/usr/bin/melt',str(xml),'-consumer',f'avformat:{out}/moving-native.mkv','vcodec=ffv1','pix_fmt=bgra','an=1','real_time=-1','threads=1'],env=env,stdin=subprocess.DEVNULL,stdout=log,stderr=subprocess.STDOUT,check=True,timeout=40)
def decode(path):
    raw=subprocess.check_output(['ffmpeg','-v','error','-i',str(path),'-pix_fmt','rgba','-f','rawvideo','-'])
    return np.frombuffer(raw,np.uint8).reshape(26,h,w,4)
sources=[decode(out/f'moving-{side}.mkv') for side in ('a','b')];actual=decode(out/'moving-native.mkv')
errors=[]
for n in range(26):
    src=sources[int(n>=13)][n].astype(np.float32)/255
    src[...,:3]*=src[...,3:4]
    expected=render(src,n,360,True,48,'transform-then-lens',PRESETS['reference'])
    delta=np.abs(expected.astype(int)-actual[n].astype(int))
    assert delta.max()<=1,(n,int(delta.max()))
    errors.append(int(delta.max()))
(out/'moving-parity.json').write_text(json.dumps(dict(frames=26,max_channel_error=max(errors),errors=errors),indent=2)+'\n')
subprocess.run(['ffmpeg','-v','error','-y','-i',str(out/'moving-native.mkv'),'-c:v','libx264','-crf','16','-pix_fmt','yuv420p',str(out/'moving-native.mp4')],check=True)
print('PASS: decoded moving-video graph, 26 frames, max channel error',max(errors),flush=True)
