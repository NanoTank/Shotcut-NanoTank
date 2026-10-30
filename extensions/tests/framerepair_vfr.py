#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Independent Phase 2B original-image, native-PTS and audio oracle."""
import argparse
from fractions import Fraction as F
import hashlib,json,os,sys
from pathlib import Path
from workspace import Workspace
ROOT=Path(__file__).resolve().parents[2]
p=argparse.ArgumentParser(description=__doc__);p.add_argument('--bundle',type=Path);p.add_argument('--worker',type=Path);p.add_argument('--keep-for-review',action='store_true');a=p.parse_args()
w=Workspace('framerepair','phase2b',manual=a.keep_for_review);work=w.path
runtime=(a.bundle or ROOT/'.local-sdk/runtime/Shotcut.app').resolve();ff=runtime/'bin/ffmpeg';fp=runtime/'bin/ffprobe'
worker=(a.worker or ROOT/'extensions/cleanup/framerepair_worker.py').resolve();env=dict(os.environ,LD_LIBRARY_PATH=str(runtime/'lib'));results=[]
def run(args):return w.run(list(map(str,args)),check=True,capture_output=True,env=env,timeout=240)
def execute(cmd,source,extra=(),ok=True):
 r=w.run(list(map(str,[sys.executable,worker,cmd,'--input',source,'--cache',work/'cache','--ffmpeg',ff,'--ffprobe',fp,'--libdir',runtime/'lib',*extra])),capture_output=True,timeout=240)
 events=[json.loads(l) for l in r.stdout.splitlines()];assert bool(r.returncode==0)==ok,events
 return events[-1].get('result',events[-1])
def pix(i):return bytes((i*17+x*3+y*7+c*61)%256 for y in range(24) for x in range(32) for c in range(3))
def fixture(name,rate,ids,aac=False,vfr=False,near=False,container=None):
 raw=work/(name+'.rgb')
 with raw.open('wb') as rawout:
  for n,i in enumerate(ids):
   data=pix(i)
   if near and n%2:data=bytes([(data[0]+1)%256])+data[1:]
   rawout.write(data)
 out=work/(name+('.'+container if container else '.mp4' if aac else '.mkv'))
 duration=F(len(ids))/rate
 args=[ff,'-v','error','-n','-f','rawvideo','-pixel_format','rgb24','-video_size','32x24','-framerate',rate,'-i',raw,
       '-f','lavfi','-i',f'aevalsrc=if(lt(mod(t\\,1)\\,0.03)\\,sin(2*PI*997*t)\\,0):s=48000:d={float(duration):.9f}']
 if vfr:args+=['-vf','setpts=if(lt(N\\,30)\\,N\\,30+(N-30)*2)/(60*TB)','-fps_mode','vfr']
 if aac:args+=['-c:v','libx264rgb','-crf','0','-preset','ultrafast','-bf','0','-c:a','aac','-b:a','128k']
 else:args+=['-c:v','ffv1','-pix_fmt','bgr0','-c:a','pcm_s16le']
 run([*args,'-threads','1',out]);return out

def rgb(path):
 data=run([ff,'-v','error','-i',path,'-map','0:v:0','-pix_fmt','rgb24','-fps_mode','passthrough','-threads','1','-f','rawvideo','-']).stdout
 return [data[i:i+2304] for i in range(0,len(data),2304)]
def aud(path,seek=None,trim=None,fast=False):
 args=[ff,'-v','error']
 if seek is not None and fast:args+=['-ss',str(seek)]
 args+=['-i',path,'-map','0:a:0','-c:a','pcm_f64le']
 if seek is not None and not fast:args+=['-ss',str(seek)]
 if trim:args+=['-t',str(trim)]
 return run([*args,'-f','f64le','-']).stdout

def times(path):
 info=json.loads(run([fp,'-v','error','-fflags','+nofillin','-select_streams','v:0','-show_frames','-show_streams','-show_format','-show_entries','frame=pts,duration:stream=time_base:format=duration','-of','json',path]).stdout)
 tick=F(info['streams'][0]['time_base']);return [F(f['pts'])*tick for f in info['frames']],tick,F(info['format']['duration']),[F(f['duration'])*tick if f.get('duration') else None for f in info['frames']]

def planfile(source,report,decisions,start='0',end=None):
 path=work/(source.stem+'.plan.json');path.write_text(json.dumps(dict(source_sha256=report['source_sha256'],start=start,end=end or report['duration'],accept_suggestion=False,decisions={str(k):v for k,v in decisions.items()})))
 return path

def positive(name,rate,ids,aac=False):
 source=fixture(name,rate,ids,aac);original=hashlib.sha256(source.read_bytes()).hexdigest()
 report=execute('inspect',source);assert report['timeline_eligible'],report['timeline_blockers']
 before=rgb(source);assert before==[pix(i) for i in ids]
 removed=[i for i in range(1,len(ids)-1) if ids[i]==ids[i-1]];kept=[i for i in range(len(ids)) if i not in removed]
 assert [r['index'] for r in report['inspector'] if r['exact']]==[i for i in range(1,len(ids)) if ids[i]==ids[i-1]]
 plan=planfile(source,report,{i:'drop' for i in removed});extra=['--plan',plan]
 approved=execute('timeline-plan',source,extra);assert approved['kept']==kept and approved['removed']==removed and not approved['unsafe_removed']
 original_pts,tick,duration,original_durations=times(source);fingerprints=[];fast_seek_offsets=[]
 for repeat in (1,2):
  out=work/(name+f'-repair{repeat}'+('.mp4' if aac else '.mkv'))
  manifest=execute('vfr-repair',source,[*extra,'--output',out]);after=rgb(out)
  assert after==[before[i] for i in kept],name
  output_pts,output_tick,output_duration,output_durations=times(out)
  assert all(x==original_pts[i] for x,i in zip(output_pts,kept)) and len(output_pts)==len(kept)
  assert duration==output_duration
  expected_durations=[original_pts[kept[k+1]]-original_pts[i] if k+1<len(kept) else duration-original_pts[i] for k,i in enumerate(kept)]
  assert all(actual==expected or (actual is None and not aac) for i,(actual,expected) in enumerate(zip(output_durations,expected_durations))),'Explicit duration or implicit next-PTS/track-end hold'
  assert aud(source)==aud(out),'Full decoded samples including AAC priming/end padding'
  for seek in (F(98,100),F(198,100),F(max(1,int(F(len(ids))/rate)-1))-F(2,100)):
   assert aud(source,float(seek),.15)==aud(out,float(seek),.15),'Accurate reopened audio seek/trim sample oracle'
   left=aud(source,float(seek),.15,fast=True);right=aud(out,float(seek),.15,fast=True)
   # Input-side -ss depends on the video keyframe index. Matroska/PCM can
   # return packet-boundary pre-roll even with byte/PTS-identical audio packets.
   # Exact seek above uses decoded sample positions. Record this separate limit.
   limit=48 if aac else int(F(48000)/rate)+1
   assert abs(len(left)-len(right))<=limit*8,('Fast seek sample-count deviation',name,len(left),len(right))
   shifts=[shift for shift in range(-limit,limit+1) if left[max(0,shift)*8:min(len(left),len(right)+shift*8)]==right[max(0,-shift)*8:min(len(right),len(left)-shift*8)]]
   assert shifts,('Fast seek waveform beyond qualified bound',name)
   fast_seek_offsets.append(dict(position=str(seek),samples=min(shifts,key=abs)))
  mapping=[json.loads(l) for l in Path(str(out)+'.frames.jsonl').read_text().splitlines()]
  assert [m['source_frame'] for m in mapping]==kept
  assert sum(F(m['hold_duration']) for m in mapping)==duration
  assert [F(m['source_pts']) for m in mapping]==[original_pts[i] for i in kept]
  fingerprints.append([(m['source_frame'],m['output_pts'],m['decoded_sha256']) for m in mapping])
  # Reopen through ffprobe and full decoder is deliberately repeated.
  assert execute('vfr-repair',source,[*extra,'--output',out],ok=False)
 assert fingerprints[0]==fingerprints[1]
 view=execute('frame-view',source,[*extra,'--frame',str(removed[0]),'--height','360'])
 assert view['previous_kept']<view['index'] and Path(view['original']).read_bytes()==Path(view['proposed']).read_bytes()
 preview=execute('vfr-preview',source,[*extra,'--start','0','--duration','1','--height','360'])
 assert execute('vfr-preview',source,[*extra,'--start','0','--duration','1','--height','360'])==preview
 assert Path(preview['before']).read_bytes()==Path(preview['after']).read_bytes(),'All five synchronized held images'
 # Range restricted plan and rejecting one automatic duplicate never changes source positions.
 scope=planfile(source,report,{i:'drop' for i in removed},start=str(original_pts[removed[0]]),end=str(original_pts[removed[0]+1]))
 scoped=execute('timeline-plan',source,['--plan',scope]);assert scoped['removed']==[removed[0]]
 assert hashlib.sha256(source.read_bytes()).hexdigest()==original
 results.append(dict(case=name,frames=len(ids),removed=removed,kept=kept,pts_preserved=True,audio_samples_and_seeks_equal=True,reproducible=True,aac=aac,fast_seek_offsets=fast_seek_offsets,source=str(source)))
 return source,report

for rate in (F(25),F(30),F(50),F(60),F(24000,1001),F(30000,1001),F(60000,1001)):
 n=120;ids=[i if i not in (11,22,39,51,70) else i-1 for i in range(n)]
 positive('irregular-'+str(rate).replace('/','-'),rate,ids)
positive('single',F(30),[i if i!=31 else 30 for i in range(90)])
positive('changing',F(60),[i//2 if i<60 else 30+(i-60)//5*4+min((i-60)%5,3) if i<120 else i-30 if i!=151 else 120 for i in range(180)])
source,report=positive('aac-h264',F(30),[i if i not in (11,22,39,51,70) else i-1 for i in range(120)],True)
positive('aac-long-markers',F(30000,1001),[i if i%97!=41 else i-1 for i in range(1800)],True)
# Independent manual control and unsafe removal refusal.
plan=planfile(source,report,{10:'drop',11:'drop'});out=work/'experimental.mp4'
execute('vfr-repair',source,['--plan',plan,'--output',out],ok=False);assert not out.exists()
experimental=execute('vfr-repair',source,['--plan',plan,'--experimental','--output',out]);assert experimental['plan']['unsafe_removed']==[10,11]
assert rgb(out)==[pix(i if i not in (11,22,39,51,70) else i-1) for i in range(120) if i not in (10,11)]
results.append(dict(case='unsafe-content-removal-explicit',unsafe=[10,11],guard_and_decoded_oracle=True))
for name,ids in [('still',[0]*120),('scene-cut',[0]*60+[20]*60),('native',list(range(120)))]:
 source=fixture(name,F(60),ids);report=execute('inspect',source);assert not report['suggested_drop']
 results.append(dict(case=name,no_automatic_removal=True))
source=fixture('vfr',F(60),[i//2 for i in range(120)],vfr=True);report=execute('inspect',source);assert not report['timeline_eligible']
execute('vfr-repair',source,['--output',work/'vfr-forbidden.mkv'],ok=False);results.append(dict(case='input-vfr-explicitly-unsupported',blockers=report['timeline_blockers']))
# Threshold changes affect near-image classification only, never replace exact hashes.
source=fixture('near-manual',F(30),[i//2 for i in range(90)],near=True)
report=execute('inspect',source);assert report['near_duplicates']>0 and not report['exact_duplicates']
strict=execute('inspect',source,['--threshold','0']);assert strict['near_duplicates']<report['near_duplicates']
plan=planfile(source,report,{11:'drop'});execute('timeline-plan',source,['--plan',plan],ok=False)
approved=execute('timeline-plan',source,['--plan',plan,'--experimental']);assert approved['unsafe_removed']==[11]
results.append(dict(case='near-threshold-manual',exact=report['exact_duplicates'],near=report['near_duplicates'],threshold_zero_near=strict['near_duplicates'],unsafe_guard=True))
# Lossless YUV H.264/AAC is tested separately from RGB H.264.
rgbsource=work/'aac-h264.mp4';source=work/'aac-yuv420.mp4'
run([ff,'-v','error','-n','-i',rgbsource,'-c:v','libx264','-crf','0','-pix_fmt','yuv420p','-bf','0','-threads','1','-c:a','copy',source])
report=execute('inspect',source);assert report['timeline_eligible']
plan=planfile(source,report,{11:'drop',22:'drop'});out=work/'aac-yuv420-repaired.mp4'
execute('vfr-repair',source,['--plan',plan,'--output',out]);assert aud(source)==aud(out)
before=rgb(source);assert rgb(out)==[frame for i,frame in enumerate(before) if i not in (11,22)]
results.append(dict(case='h264-yuv420-aac',lossless_native_and_rgb_oracle=True,audio_samples_equal=True))
# Manual confirmation of a deliberate still is allowed but never called a fault.
source=work/'still.mkv';report=execute('inspect',source);plan=planfile(source,report,{i:'drop' for i in range(1,119)})
preview=execute('vfr-preview',source,['--plan',plan,'--start','0','--duration','1','--height','360'])
assert len(preview['kept'])==2 and Path(preview['before']).read_bytes()==Path(preview['after']).read_bytes()
results.append(dict(case='manual-still-five-comparison-positions',five_positions_even_with_two_kept_frames=True))
# Wrong source identity and stale decisions must fail before any output publication.
source=work/'aac-yuv420.mp4';plan=work/'aac-yuv420.plan.json'
plan.write_text(json.dumps(dict(source_sha256='0'*64,decisions={'11':'drop'})))
execute('vfr-repair',source,['--plan',plan,'--output',work/'wrong-source.mp4'],ok=False);assert not (work/'wrong-source.mp4').exists()
results.append(dict(case='stale-source-plan-rejected',no_output=True))
# A fine original time base must never be rounded into Matroska milliseconds.
source=fixture('fine-clock',F(30),[i if i!=11 else 10 for i in range(90)],container='nut')
report=execute('inspect',source);assert not report['timeline_eligible'] and any('Millisekundenraster' in reason for reason in report['timeline_blockers'])
execute('vfr-repair',source,['--output',work/'fine-clock-forbidden.mkv'],ok=False)
results.append(dict(case='no-new-container-time-rounding',fine_native_clock_rejected=True))
# Inject a real wrong encoder output: post-verification must reject and remove
# every owned partial/sidecar instead of publishing a damaged variant.
source=work/'aac-h264.mp4';report=execute('inspect',source);plan=planfile(source,report,{11:'drop'})
wrapper=work/'wrong-encoder.py'
wrapper.write_text('#!/usr/bin/python3\nimport os,sys\nargs=sys.argv[1:]\nif any(".partial" in arg for arg in args) and "-vf" in args:args[args.index("-vf")+1]="hflip"\nos.execv('+repr(str(ff))+',['+repr(str(ff))+',*args])\n');wrapper.chmod(0o755)
bad=work/'must-not-publish.mp4';execute('vfr-repair',source,['--plan',plan,'--ffmpeg',wrapper,'--output',bad],ok=False)
assert not bad.exists() and not Path(str(bad)+'.frames.jsonl').exists() and not Path(str(bad)+'.framerepair.json').exists() and not list(work.glob('.*.partial.mp4'))
results.append(dict(case='bad-vfr-output-rejected',no_partial_or_sidecars=True))
(work/'result.json').write_text(json.dumps(dict(tests=len(results),results=results,worker_sha256=hashlib.sha256(worker.read_bytes()).hexdigest()),indent=2))
print(json.dumps(dict(work=str(work),tests=len(results)),indent=2));w.success()
