#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Independent native-200-fps seeks compared with the actual GUI ramp export."""
import copy
import json
import math
from fractions import Fraction
import xml.etree.ElementTree as ET
from pathlib import Path


def audio_timing(info, duration=None):
    if duration is None:
        video=next(s for s in info['streams'] if s['codec_type']=='video')
        duration=sum(f['media_type']=='video' for f in info['frames'])/float(Fraction(video['r_frame_rate']))
    stream=next(s for s in info['streams'] if s['codec_type']=='audio')
    rate=int(stream['sample_rate']);samples=0;max_error=0.0
    frames=[f for f in info['frames'] if f['media_type']=='audio']
    assert frames, 'audio frames missing'
    for frame in frames:
        error=abs(float(frame['best_effort_timestamp_time'])-samples/rate)
        max_error=max(max_error,error)
        assert error<0.0011,'audio timestamp discontinuity or offset'
        samples+=frame['nb_samples']
    assert samples==round(duration*rate),'audio duration must equal the complete ramp'
    return dict(samples=samples,sample_rate=rate,seconds=samples/rate,max_pts_error=max_error)


def check(work, bundle, workspace, env, source_duration=4, source_fps=Fraction(200), source_count=800, exports=None):
    root = ET.parse(work/'ramp-pitch0.mlt').getroot()
    chain = root.find('chain')
    mapping = chain.find("link/property[@name='speed_map']").text
    keys=[]
    for item in mapping.split(';'):
        pos,value=item.split('=')
        mode='c' if pos.endswith('c') else ''
        position=pos.rstrip('c')
        if ':' in position:
            h,m,s=map(Fraction,position.split(':'))
            frame=round((3600*h+60*m+s)*25)
        else:frame=int(position)
        keys.append((frame,float(value),mode))
    def speed(p):
        for (lo,a,mode),(hi,b,_) in zip(keys,keys[1:]):
            if lo<=p<=hi:
                t=(p-lo)/(hi-lo)
                if mode=='c':t=(1-math.cos(math.pi*t))/2
                return a+(b-a)*t
        return keys[-1][1]
    count=int(chain.find("property[@name='length']").text)
    times=[0.0]
    for p in range(count):times.append(times[-1]+speed(p)/25)
    assert times[-2]<float(source_duration)<=times[-1]+1e-9 and times[-1]-float(source_duration)<1/25
    positions=sorted(set([0,1,18,19,20,count//4,count//2,count-27,count-26,count-25,count-3,count-2,count-1]))
    expected=[math.floor(times[p]*float(source_fps)) for p in positions]
    source=chain.find("property[@name='resource']").text
    native=ET.Element('mlt',producer='samples')
    profile=copy.deepcopy(root.find('profile'))
    profile.set('frame_rate_num',str(source_fps.numerator));profile.set('frame_rate_den',str(source_fps.denominator))
    native.append(profile)
    nc=ET.SubElement(native,'chain',id='native',**{'in':'0','out':str(source_count-1)})
    for k,v in {'resource':source,'mlt_service':'avformat','length':str(source_count)}.items():
        ET.SubElement(nc,'property',name=k).text=v
    pl=ET.SubElement(native,'playlist',id='samples')
    candidates=[]
    for n in expected:
        group=sorted(set([max(0,n-1),n,min(source_count-1,n+1)]));candidates.append(group)
        for f in group:ET.SubElement(pl,'entry',producer='native',**{'in':str(f),'out':str(f)})
    xml=work/'native-oracle.mlt';ET.ElementTree(native).write(xml)
    output=work/'native-oracle.mkv'
    with (work/'native-oracle.log').open('wb') as log:
        workspace.run([str(bundle/'bin/melt'),str(xml),'-consumer',f'avformat:{output}',
                       'vcodec=ffv1','pix_fmt=yuv422p','an=1','real_time=-1','threads=1'],
                      env=env,stdout=log,stderr=log,check=True,timeout=300)
    def hashes(path):
        data=workspace.run(['ffmpeg','-v','error','-i',str(path),'-map','0:v:0','-pix_fmt','yuv422p',
                            '-f','framehash','-hash','sha256','-'],capture_output=True,check=True).stdout.decode()
        return [l.split(',')[-1].strip() for l in data.splitlines() if not l.startswith('#')]
    exports = exports or work
    reference=hashes(output);ramp=hashes(exports/'ramp-pitch0.mkv');pitch=hashes(exports/'ramp-pitch1.mkv')
    assert ramp==pitch,'pitch mode must not alter video'
    assert len(reference)==sum(map(len,candidates)) and len(ramp)==count
    checks=[];offset=0
    for p,n,group in zip(positions,expected,candidates):
        matches=[f for f,h in zip(group,reference[offset:offset+len(group)]) if h==ramp[p]]
        assert matches,f'Output {p} does not match native source frame near {n}'
        chosen=min(matches,key=lambda f:abs(f-n));offset+=len(group)
        checks.append(dict(output_frame=p,native_frame=chosen,expected=n,intermediate=chosen%8!=0))
    assert any(c['intermediate'] for c in checks)
    assert checks[0]['native_frame']==0 and checks[-1]['native_frame'] >= source_count-math.ceil(float(source_fps)/25)-1
    duplicates=[i for i in range(1,len(ramp)) if ramp[i]==ramp[i-1]]
    report=dict(checks=checks,source_interval_end=times[-1],last_source_time=times[-2],
                complete_source_coverage=True,additional_frames_observed=True,
                pitch_video_identical=True,adjacent_identical_frames=duplicates)
    (work/'frame-oracle.json').write_text(json.dumps(report,indent=2)+'\n')
    output.unlink() # Oracle is reproducible; retain the small audit and manual ramp exports.
    return report
