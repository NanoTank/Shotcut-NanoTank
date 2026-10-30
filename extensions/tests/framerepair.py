#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Independent decoded RGB oracle and sample/timestamp tests for FrameRepair."""
import argparse
from fractions import Fraction as F
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
from workspace import Workspace

ROOT=Path(__file__).resolve().parents[2]
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--keep-for-review',action='store_true')
p.add_argument('--bundle',type=Path)
p.add_argument('--worker',type=Path)
a=p.parse_args();w=Workspace('framerepair','phase2a',manual=a.keep_for_review);work=w.path
runtime=(a.bundle or ROOT/'.local-sdk/runtime/Shotcut.app').resolve()
ffmpeg=runtime/'bin/ffmpeg';ffprobe=runtime/'bin/ffprobe';env=dict(os.environ,LD_LIBRARY_PATH=str(runtime/'lib'))
worker=(a.worker or ROOT/'extensions/cleanup/framerepair_worker.py').resolve();results=[]
def run(args,**kwargs):
    return w.run(list(map(str,args)),check=True,timeout=180,**kwargs)
def execute(command,source,extra=(),ok=True):
    args=[sys.executable,worker,command,'--input',source,'--cache',work/'cache','--ffmpeg',ffmpeg,'--ffprobe',ffprobe,'--libdir',runtime/'lib',*extra]
    result=w.run(list(map(str,args)),capture_output=True,timeout=180)
    events=[json.loads(line) for line in result.stdout.decode().splitlines() if line.strip()]
    if ok: assert result.returncode==0,events
    else: assert result.returncode!=0,events
    return events[-1]
def pixels(i):
    # Entire full-raster frame changes; each unique ID is independently observable.
    return bytes((i*17+x*3+y*7+c*61)%256 for y in range(24) for x in range(32) for c in range(3))
def fixture(name,rate,ids,container='mkv',audio=True,vfr=False,near=False):
    path=work/(name+'.'+container);raw=work/(name+'.rgb')
    with raw.open('wb') as out:
        for n,i in enumerate(ids):
            data=pixels(i)
            if near and n%2:data=bytes((min(255,x+1) if k==0 else x) for k,x in enumerate(data))
            out.write(data)
    command=[ffmpeg,'-v','error','-n','-f','rawvideo','-pixel_format','rgb24','-video_size','32x24','-framerate',str(rate),'-i',raw]
    if audio:command += ['-f','lavfi','-i',f'sine=frequency=997:sample_rate=48000:duration={float(F(len(ids))/rate):.9f}']
    if vfr:command+=['-vf','setpts=if(lt(N\\,30)\\,N\\,30+(N-30)*2)/(60*TB)','-fps_mode','vfr']
    command+=['-c:v','ffv1','-pix_fmt','bgr0','-threads','1']
    if audio:command+=['-c:a','pcm_s16le']
    command += [path];run(command,env=env,capture_output=True)
    return path

def rgb(path):
    data=run([ffmpeg,'-v','error','-i',path,'-map','0:v:0','-pix_fmt','rgb24','-fps_mode','passthrough','-threads','1','-f','rawvideo','-'],env=env,capture_output=True).stdout
    size=32*24*3;assert len(data)%size==0
    return [data[i:i+size] for i in range(0,len(data),size)]
def audio(path):
    return run([ffmpeg,'-v','error','-i',path,'-map','0:a:0','-c:a','pcm_s16le','-f','s16le','-'],env=env,capture_output=True).stdout

def positive(name,rate,ids,container='mkv'):
    source=fixture(name,rate,ids,container);original_hash=hashlib.sha256(source.read_bytes()).hexdigest()
    report=execute('analyze',source)['result'];assert report['eligible'],report
    expected=[n for n,i in enumerate(ids) if n==0 or ids[n]!=ids[n-1]]
    assert report['selected']==expected
    before=rgb(source);assert before==[pixels(i) for i in ids], 'Independent RGB source oracle'
    outputs=[]
    for repeat in (1,2):
        output=work/f'{name}-repair-{repeat}.mkv'
        manifest=execute('repair',source,('--output',output))['result']
        after=rgb(output);assert after==[before[i] for i in expected], 'Independent selected RGB sequence'
        assert audio(source)==audio(output), 'Every PCM sample and sample count'
        mapping=[json.loads(line) for line in Path(str(output)+'.frames.jsonl').read_text().splitlines()]
        assert [m['source_frame'] for m in mapping]==expected
        out_rate=F(manifest['output_rate']);assert F(len(after))/out_rate==F(len(ids))/rate
        assert all(F(m['output_pts'])==F(i)/out_rate for i,m in enumerate(mapping))
        outputs.append([hashlib.sha256(f).hexdigest() for f in after])
    assert outputs[0]==outputs[1], 'Reproducible decoded results'
    assert hashlib.sha256(source.read_bytes()).hexdigest()==original_hash
    preview=execute('preview',source,('--start','0.2','--duration','0.8','--height','360'))['result']
    assert Path(preview['before']).is_file() and Path(preview['after']).is_file()
    again=execute('preview',source,('--start','0.2','--duration','0.8','--height','360'))['result'];assert again==preview
    # Existing destination must not be overwritten.
    execute('repair',source,('--output',work/f'{name}-repair-1.mkv'),ok=False)
    results.append(dict(case=name,eligible=True,pattern=report['pattern'],original_sha256=original_hash,frames=len(ids),kept=len(expected),independent_rgb=True,audio_samples_equal=True,repeated=True))
    return source

source=positive('60-to-30',F(60),[n//2 for n in range(120)])
positive('50-to-25',F(50),[n//2 for n in range(100)],'avi')
# 4 unique frames followed by a repeated fourth: one repeat per five source frames.
positive('30-to-24',F(30),[(n//5)*4+min(n%5,3) for n in range(60)],'nut')
positive('30-to-24-phase3',F(30),[(n*4+2)//5 for n in range(60)])
positive('30000-1001-to-24000-1001',F(30000,1001),[(n//5)*4+min(n%5,3) for n in range(60)])
positive('60000-1001-to-30000-1001',F(60000,1001),[n//2 for n in range(120)])
for name,rate,ids,kw in [
    ('single-repeat',F(60),[n if n!=31 else 30 for n in range(120)],{}),
    ('irregular',F(60),[n if n not in (11,22,39,51,70) else n-1 for n in range(120)],{}),
    ('still',F(60),[0]*120,{}),
    ('static-scene',F(30),[2]*60,{}),
    ('scene-cut',F(60),[0]*60+[20]*60,{}),
    ('native-motion',F(60),list(range(120)),{}),
    ('native-24000-1001',F(24000,1001),list(range(48)),{}),
    ('vfr',F(60),[n//2 for n in range(120)],dict(vfr=True)),
    ('near-repeats',F(60),[n//2 for n in range(120)],dict(near=True)),
]:
    clip=fixture(name,rate,ids,**kw);report=execute('analyze',clip)['result'];assert not report['eligible'],(name,report)
    if name=='near-repeats':assert report['near_duplicates']>0
    output=work/(name+'-forbidden.mkv');execute('repair',clip,('--output',output),ok=False);assert not output.exists()
    results.append(dict(case=name,eligible=False,near=report['near_duplicates'],exact=report['exact_duplicates'],problems=report['problems']))
# H.264/RGB MP4 without audio: another codec/container with an independent RGB oracle.
mp4=work/'h264-rgb.mp4'
run([ffmpeg,'-v','error','-i',source,'-an','-c:v','libx264rgb','-crf','0','-preset','ultrafast','-threads','1',mp4],env=env,capture_output=True)
h264_report=execute('analyze',mp4)['result'];assert h264_report['eligible'],h264_report
h264_output=work/'h264-rgb-repaired.mkv';h264=execute('repair',mp4,('--output',h264_output))['result']
assert rgb(h264_output)==rgb(mp4)[::2]
results.append(dict(case='h264-rgb-mp4-silent',eligible=True,independent_rgb=True))
aac=work/'aac.mp4'
run([ffmpeg,'-v','error','-i',source,'-c:v','libx264rgb','-crf','0','-preset','ultrafast','-threads','1','-c:a','aac',aac],env=env,capture_output=True)
aac_report=execute('analyze',aac)['result'];assert not aac_report['eligible'] and any('PCM' in p for p in aac_report['problems'])
results.append(dict(case='aac-diagnosis-only',eligible=False,problems=aac_report['problems']))

# Fault injection: best-effort timestamps must not conceal missing original PTS.
missing_probe=work/'missing-pts-ffprobe'
missing_probe.write_text('#!'+sys.executable+'\nimport subprocess,sys,json\nr=subprocess.run(['+repr(str(ffprobe))+',*sys.argv[1:]],capture_output=True)\ndata=r.stdout\nif r.returncode==0 and "-show_frames" in sys.argv:\n d=json.loads(data);d["frames"][10].pop("pts",None);data=json.dumps(d).encode()\nsys.stdout.buffer.write(data);sys.stderr.buffer.write(r.stderr);raise SystemExit(r.returncode)\n');missing_probe.chmod(0o755)
missing_report=execute('analyze',source,('--ffprobe',missing_probe))['result']
assert missing_report['missing_pts']==[10] and not missing_report['eligible'] and not missing_report['technical_eligible']
results.append(dict(case='missing-original-pts',eligible=False,missing_pts=[10]))

# A long final hold is VFR even when every preceding PTS matches a CFR grid.
end_probe=work/'partial-end-ffprobe'
end_probe.write_text('#!'+sys.executable+'\nimport subprocess,sys,json\nr=subprocess.run(['+repr(str(ffprobe))+',*sys.argv[1:]],capture_output=True)\ndata=r.stdout\nif r.returncode==0 and "-show_frames" in sys.argv:\n d=json.loads(data);d["frames"][-1]["duration"]=500;data=json.dumps(d).encode()\nsys.stdout.buffer.write(data);sys.stderr.buffer.write(r.stderr);raise SystemExit(r.returncode)\n');end_probe.chmod(0o755)
end_report=execute('analyze',source,('--ffprobe',end_probe))['result'];assert not end_report['eligible'] and not end_report['technical_eligible']
results.append(dict(case='non-cfr-final-hold',eligible=False))

# Native format changes cannot be disguised by rawvideo's normalized output format.
format_probe=work/'changing-format-ffprobe'
format_probe.write_text('#!'+sys.executable+'\nimport subprocess,sys,json\nr=subprocess.run(['+repr(str(ffprobe))+',*sys.argv[1:]],capture_output=True)\ndata=r.stdout\nif r.returncode==0 and "-show_frames" in sys.argv:\n d=json.loads(data);d["frames"][10]["pix_fmt"]="gbrp16le";data=json.dumps(d).encode()\nsys.stdout.buffer.write(data);sys.stderr.buffer.write(r.stderr);raise SystemExit(r.returncode)\n');format_probe.chmod(0o755)
format_report=execute('analyze',source,('--ffprobe',format_probe))['result'];assert format_report['frame_format_changes']==[10] and not format_report['eligible'] and not format_report['technical_eligible']
results.append(dict(case='changing-native-format',eligible=False))

# Playlist bytes cannot identify externally referenced frame content: refuse them.
playlist_probe=work/'playlist-ffprobe'
playlist_probe.write_text('#!'+sys.executable+'\nimport subprocess,sys,json\nr=subprocess.run(['+repr(str(ffprobe))+',*sys.argv[1:]],capture_output=True)\ndata=r.stdout\nif r.returncode==0 and "-show_format" in sys.argv:\n d=json.loads(data);d["format"]["format_name"]="hls";data=json.dumps(d).encode()\nsys.stdout.buffer.write(data);sys.stderr.buffer.write(r.stderr);raise SystemExit(r.returncode)\n');playlist_probe.chmod(0o755)
execute('analyze',source,('--ffprobe',playlist_probe),ok=False)
results.append(dict(case='external-playlist-container',eligible=False))

# Explicitly requested unsafe decimation still preserves time/audio and is labelled.
manual_source=work/'single-repeat.mkv';manual_output=work/'experimental.mkv'
manual=execute('repair',manual_source,('--experimental','--period','2','--phase','1','--output',manual_output))['result']
assert manual['analysis']['experimental'] and 'experimentell' in manual['analysis']['confidence']
assert rgb(manual_output)==rgb(manual_source)[::2] and audio(manual_output)==audio(manual_source)
execute('repair',work/'vfr.mkv',('--experimental','--output',work/'vfr-experimental.mkv'),ok=False)
# Corrupted encoder output must never be published or leave a partial media file.
wrapper=work/'corrupt-ffmpeg';wrapper.write_text('#!'+sys.executable+'\nimport subprocess,sys\nfrom pathlib import Path\nr=subprocess.call(['+repr(str(ffmpeg))+',*sys.argv[1:]])\nif r==0 and sys.argv[-1].endswith(".partial.mkv"):\n p=Path(sys.argv[-1]);data=p.read_bytes();p.write_bytes(data[:len(data)//3])\nraise SystemExit(r)\n');wrapper.chmod(0o755)
corrupt=work/'corrupt.mkv';execute('repair',source,('--ffmpeg',wrapper,'--output',corrupt),ok=False)
assert not corrupt.exists() and not list(work.glob('*.partial.mkv')) and not Path(str(corrupt)+'.framerepair.json').exists()
# Real 4K decode/full-raster analysis smoke, independent of preview scaling.
fourk=work/'4k.mkv'
run([ffmpeg,'-v','error','-f','lavfi','-i','testsrc2=s=3840x2160:r=30:d=0.533333333',
     '-vf','fps=60','-frames:v','32','-c:v','ffv1','-threads','1',fourk],env=env,capture_output=True)
fourk_report=execute('analyze',fourk)['result'];assert fourk_report['video']['width']==3840 and fourk_report['frames']==32
execute('repair',source,('--expected-source-sha256','0'*64,'--output',work/'stale-source.mkv'),ok=False)
assert not (work/'stale-source.mkv').exists()
# Cache corruption is detected rather than silently trusted.
analysis=execute('analyze',source);framefile=Path(analysis['analysis_path']).with_name('frames.json');framefile.write_text('[]')
execute('analyze',source,ok=False)

# Cancel a real analysis process; owned descendants must stop before workspace cleanup.
cancel_env=dict(env)
child=subprocess.Popen([sys.executable,str(worker),'analyze','--input',str(source),'--cache',str(work/'cancel-cache'),
                        '--ffmpeg',str(ffmpeg),'--ffprobe',str(ffprobe),'--libdir',str(runtime/'lib')],stdout=subprocess.PIPE,stderr=subprocess.PIPE)
line=child.stdout.readline();assert line;child.terminate();child.communicate(timeout=10);assert child.returncode!=0
(work/'results.json').write_text(json.dumps(dict(cases=results,cancellation=True,experimental_verified=True,corrupt_output_rejected=True,cache_corruption_rejected=True,full_resolution_4k=True),indent=2)+'\n');w.success()
print(json.dumps(dict(work=str(work),reports=str(w.report_path),cases=len(results))))
