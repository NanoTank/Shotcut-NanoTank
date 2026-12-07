# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Independent 640x360 media with deliberately sampled cadence faults."""
from bisect import bisect_left
from fractions import Fraction
import json
import math
from pathlib import Path
import random
import sys
import subprocess

from PIL import Image, ImageDraw

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"cadence_phase1"))
from media import FFMPEG, TIMING, VIDEO, expression, run, sha256, write_json

CLOCK = 120_000
COUNT = 560
W,H = 640,360
NAMES = {
    "P01":"period 7, one omission and an extra repeat",
    "P02":"unequal repeating gaps 4/7/5",
    "P03":"fractional 31/7 frame cadence",
    "P04":"local phase shift with frame period 7",
    "P05":"periodic elapsed time on an irregular PTS grid",
    "P06":"nonperiodic isolated faults",
    "P07":"intact CFR with periodic motion and edited holds",
    "P08":"intact VFR with varying motion and a hold",
    "P09":"artificial repeats in visually still material",
    "P10":"local switch from frame period 8 to 6",
}


def timestamps(case):
    if case not in ("P05","P08"):
        return [i*4000 for i in range(COUNT)]
    rng=random.Random(23661+(case=="P08"))
    pts=[0]
    for _ in range(COUNT-1):
        pts.append(pts[-1]+rng.randint(2637,5943))
    return pts


def repetitions(case,pts):
    if case=="P01":
        return ({i for i in range(3,COUNT,7)}-{157})|{302}
    if case=="P02":
        return {i for i in range(1,COUNT) if (i-3)%16 in (0,4,11)}
    if case=="P03":
        return {round(Fraction(3)+k*Fraction(31,7))
                for k in range(1,130) if 0<round(3+k*Fraction(31,7))<COUNT}
    if case=="P04":
        return {i for i in range(1,COUNT) if (i<275 and i%7==3) or (i>=275 and i%7==6)}
    if case=="P05":
        out=set()
        for t in range(10244,pts[-1],32400):
            j=bisect_left(pts,t)
            i=min((j-1,j),key=lambda k:(abs(pts[k]-t),k))
            if i>0:
                out.add(i)
        return out
    if case=="P06":
        rng=random.Random(254970)
        return set(rng.sample(range(3,COUNT-3),61))
    if case=="P09":
        return set(range(11,COUNT,9))
    if case=="P10":
        return {i for i in range(1,COUNT) if (i<285 and i%8==3) or (i>=285 and i%6==1)}
    return set()


def mapping(case,pts):
    inserted=repetitions(case,pts)
    holds=[(70,86),(440,469)] if case in ("P07","P08") else [(230,245)]
    if case=="P07":
        holds += [(p,p+5) for p in (33,138,192,317,368,511)]
    values=[]
    frames=[]
    for i, t in enumerate(pts):
        hold=next((a for a,b in holds if a<=i<=b),None)
        state=hold if hold is not None else i
        duplicate=i>0 and i in inserted and hold is None
        if duplicate:
            state=values[i-1]
        values.append(state)
        natural=i>0 and hold is not None and values[i-1]==hold
        frames.append(dict(index=i,pts=t,artificial_duplicate=duplicate,
                           natural_repetition=natural,scene_change=i==349 and case!="P09"))
    # Video scene changes are introduced exactly at frame 349, independently
    # of the earlier/later object-pose schedule.
    frames[349]["artificial_duplicate"]=False
    if case!="P09":
        values[349]=349
    return values,frames


def background(level,seed):
    rng=random.Random(seed)
    image=Image.new("L",(W,H),level)
    draw=ImageDraw.Draw(image)
    for _ in range(560):
        x,y=rng.randrange(W),rng.randrange(H)
        shade=level+rng.randrange(-17,18)
        draw.rectangle((x,y,x+rng.randrange(2,35),y+rng.randrange(2,26)),fill=shade)
    return image


def render(case,values,command):
    bases=(background(62,667),background(148,1857))
    with subprocess.Popen(command,stdin=subprocess.PIPE) as stream:
        cached=None
        for i,k in enumerate(values):
            scene=int(i>=349 and case!="P09")
            state=(scene,0 if case=="P09" else k)
            if state!=cached:
                y=bases[scene].copy()
                draw=ImageDraw.Draw(y)
                u,v=Image.new("L",(W//2,H//2),128),Image.new("L",(W//2,H//2),128)
                t=state[1]/30
                x1=320+172*math.sin(1.48*t)
                y1=153+78*math.cos(1.28*t)
                x2=350+135*math.cos(.96*t)
                y2=232+69*math.sin(1.81*t)
                for x,y0,hue,ycolor in ((x1,y1,(179,87),212),(x2,y2,(94,211),35)):
                    x,y0=round(x),round(y0)
                    box=(x-25,y0-20,x+25,y0+20)
                    draw.ellipse(box,fill=ycolor)
                    draw.rectangle((x-5,y0-8,x+4,y0+8),fill=235 if ycolor<80 else 53)
                    for plane,ink in zip((u,v),hue):
                        ImageDraw.Draw(plane).ellipse(tuple(round(z/2) for z in box),fill=ink)
                planes=y.tobytes(),u.tobytes(),v.tobytes()
                cached=state
            for plane in planes:
                stream.stdin.write(plane)
        stream.stdin.close()
        if stream.wait():
            raise SystemExit(stream.returncode)


def build(work,root,chosen=None):
    root.mkdir()
    manifest={}
    for case,description in NAMES.items():
        if chosen and case not in chosen:
            continue
        print(f"Generate {case}",flush=True)
        pts=timestamps(case)
        values,frames=mapping(case,pts)
        schedule=root/(case+".mapping")
        schedule.write_text(json.dumps(values))
        graph=root/(case+".filter")
        graph.write_text(f"settb=1/{CLOCK},setpts={expression(pts)}")
        lossless=root/(case+"-lossless.nut")
        command=[*FFMPEG,"-v","error","-f","rawvideo","-pixel_format","yuv420p",
                 "-video_size",f"{W}x{H}","-framerate","30","-i","pipe:0",
                 "-filter_script:v",str(graph),*VIDEO,*TIMING,str(lossless)]
        run(work,[sys.executable,"-B",str(Path(__file__)),case,str(schedule),*command])
        low=root/(case+"-low.mp4")
        run(work,[*FFMPEG,"-v","error","-copyts","-threads:v","4","-i",str(lossless),
                  "-c:v","libx264","-threads:v","1","-preset","fast","-b:v","112k",
                  "-maxrate","112k","-bufsize","112k","-bf","3",
                  "-x264-params","lookahead-threads=1:sliced-threads=0",
                  *TIMING,"-video_track_timescale",str(CLOCK),str(low)])
        write_json(root/(case+".oracle"),dict(case=case,clock=CLOCK,frames=frames))
        manifest[case]=dict(recipe=description,variants=dict(lossless=lossless.name,low=low.name),
                            sha256=dict(lossless=sha256(lossless),low=sha256(low)))
    return manifest


if __name__=="__main__":
    case,schedule,*cmd=sys.argv[1:]
    render(case,json.loads(Path(schedule).read_text()),cmd)
