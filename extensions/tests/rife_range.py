#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Focused bounded-source MKV regression. No other extension tests are run."""
import hashlib
import json
import os
from pathlib import Path
import signal
import subprocess
import sys
import time
from fractions import Fraction
from workspace import Workspace

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root/'extensions/prototypes/rife'))
import interpolate

workspace = Workspace('rife', 'range')
work = workspace.path
real_run = interpolate.run
calls = []
def audited_run(argv, log=None):
    started = time.monotonic()
    result = real_run(argv, log)
    calls.append(dict(argv=list(map(str, argv)), seconds=time.monotonic()-started))
    return result
interpolate.run = audited_run


def make(name, duration, rate='25', extra=(), audio=False):
    path = work/name
    cmd = ['ffmpeg','-v','error','-n','-f','lavfi','-i',f'testsrc2=size=96x64:rate={rate}:duration={duration}']
    if audio:
        cmd += ['-f','lavfi','-i',f'sine=frequency=700:sample_rate=48000:duration={duration}',
                '-c:a','aac','-b:a','64k']
    cmd += ['-c:v','libx264','-preset','ultrafast','-g','250','-bf','2','-sc_threshold','0',*extra,str(path)]
    workspace.run(cmd,check=True,timeout=180,stdout=subprocess.DEVNULL)
    return path


def analyze(path, start, duration, tag):
    folder = work/tag; folder.mkdir()
    started = time.monotonic()
    a = interpolate.analyze_range(path,start,duration,True)
    elapsed = time.monotonic()-started
    interpolate.extract_range(path,folder,a)
    assert len(a['pts']) == a['count']+int(a['context'])
    assert a['analyzed_frames'] < 400, a['analyzed_frames']
    return a, folder, elapsed


print('Generate 120s and 3600s MKV with B-frames and long GOPs',flush=True)
short = make('short.mkv',120,audio=True)
long = make('long.mkv',3600,audio=True)
start,duration = Fraction(796,25),Fraction(4)
a,s,ts = analyze(short,start,duration,'short-range')
b,l,tl = analyze(long,start,duration,'long-range')
assert a['pts'] == b['pts'] and a['context'] and a['count']==100
assert a['analyzed_frames']==b['analyzed_frames']
# Independent sequential frame-index oracle, stopped after the requested range.
oracle=work/'oracle';oracle.mkdir()
workspace.run(['ffmpeg','-v','error','-n','-i',str(short),'-an',
               '-vf','trim=start_frame=796:end_frame=897,setpts=PTS-STARTPTS',
               '-frames:v','101','-fps_mode','passthrough',str(oracle/'%08d.png')],check=True,timeout=30)
def image_hashes(folder):
    return [hashlib.sha256(f.read_bytes()).hexdigest() for f in sorted(folder.glob('*.png'))]
assert image_hashes(s/'source') == image_hashes(l/'source') == image_hashes(oracle)
late,_,tt = analyze(long,Fraction(89796,25),duration,'late-range')
assert late['pts'][0]==Fraction(89796,25) and late['pts'][-1]==Fraction(89896,25)
end,_,te = analyze(long,Fraction(3596),duration,'eof-range')
assert not end['context'] and end['count']==100 and end['pts'][-1]==Fraction(89999,25)
try:
    interpolate.analyze_range(long,Fraction(3599),duration,True)
    raise AssertionError('out-of-range selection accepted')
except ValueError as error:
    assert 'exceeds' in str(error)

quantized=make('quantized.mkv',60,'30000/1001')
q,qd,tq=analyze(quantized,Fraction(955*1001,30000),Fraction(120*1001,30000),'quantized-range')
assert q['count']==120 and q['context']
qo=work/'quantized-oracle';qo.mkdir()
workspace.run(['ffmpeg','-v','error','-n','-i',str(quantized),'-an',
               '-vf','trim=start_frame=955:end_frame=1076,setpts=PTS-STARTPTS',
               '-frames:v','121','-fps_mode','passthrough',str(qo/'%08d.png')],check=True,timeout=30)
assert image_hashes(qd/'source') == image_hashes(qo)
delayed=make('delayed.mkv',60,extra=('-bf','16'))
d,dd,td=analyze(delayed,start,duration,'delayed-range')
assert d['context'] and d['probe_attempts']>1 and d['decode_guard_frames']<=32
bo=work/'delayed-oracle';bo.mkdir()
workspace.run(['ffmpeg','-v','error','-n','-i',str(delayed),'-an',
               '-vf','trim=start_frame=796:end_frame=897,setpts=PTS-STARTPTS',
               '-frames:v','101','-fps_mode','passthrough',str(bo/'%08d.png')],check=True,timeout=30)
assert image_hashes(dd/'source') == image_hashes(bo)
offset=make('offset.mkv',12,extra=('-output_ts_offset','5'))
o,_,to=analyze(offset,Fraction(31,25),duration,'offset-range')
assert o['target']==Fraction(156,25)
vfr=make('vfr.mkv',60,extra=('-vf',r'setpts=PTS+if(gte(N\,850)\,0.04/TB\,0)','-fps_mode','passthrough'))
try:
    interpolate.analyze_range(vfr,start,duration,True)
    raise AssertionError('VFR accepted')
except ValueError as error:
    assert 'Variable' in str(error) or 'constant' in str(error)

# Actual 8x RIFE, unchanged source audio, range-specific PTS/count validation.
print('Real 8x RIFE on four seconds from the one-hour MKV',flush=True)
binary=Path.home()/'Rife/rife/rife-ncnn-vulkan';model=binary.parent/'rife-v2.3'
cmd=[sys.executable,str(root/'extensions/prototypes/rife/gui_worker.py'),
     '--input',str(long),'--start','796/25','--duration','4','--factor','8',
     '--directory',str(work/'results'),'--rife-bin',str(binary),'--model',str(model)]
result=workspace.run(cmd,capture_output=True,timeout=300,check=True)
(work/'worker.log').write_bytes(result.stdout+result.stderr)
events=[json.loads(line) for line in result.stdout.decode().splitlines()]
finished=events[-1]
assert finished['event']=='result' and not finished['reused']
r=finished['report']
assert r['source_frames']==100 and r['output_frames']==800 and r['output_fps']=='200'
assert r['video_duration']=='4.000000' and r['end_context_used'] and r['audio_packet_payloads_equal']
assert any('Quellfingerabdruck' in e.get('stage','') for e in events)
assert any('RIFE ' in e.get('stage','') for e in events) # Sub-second analysis may finish between polls.

# A controlled wait in the range ffprobe makes cancellation during this otherwise
# sub-second stage deterministic. No changes to the user's FFmpeg installation.
wrappers=work/'tools';wrappers.mkdir()
import shutil
ffprobe=shutil.which('ffprobe');marker=work/'probe-wait.json'
wrapper=wrappers/'ffprobe'
wrapper.write_text('#!/usr/bin/env python3\nimport os,sys,time,json\n'
                  'if "-read_intervals" in sys.argv:\n'
                  f' open({str(marker)!r},"w").write(json.dumps(dict(pid=os.getpid(),pgid=os.getpgrp())))\n'
                  ' time.sleep(30)\n'
                  f'os.execv({ffprobe!r},[{ffprobe!r}]+sys.argv[1:])\n')
wrapper.chmod(0o755)
cancel_cmd=cmd.copy();cancel_cmd[cancel_cmd.index('--directory')+1]=str(work/'cancel-results')
env=dict(os.environ,PATH=str(wrappers)+os.pathsep+os.environ['PATH'])
log=(work/'cancel.log').open('wb')
child=subprocess.Popen(cancel_cmd,stdout=log,stderr=subprocess.STDOUT,env=env,start_new_session=True)
try:
    deadline=time.monotonic()+20
    while not marker.exists():
        assert child.poll() is None,'worker failed before range probe'
        assert time.monotonic()<deadline,'range probe not reached'
        time.sleep(.05)
    time.sleep(.9) # Observe several genuine worker heartbeats during analysis.
    began=time.monotonic();child.send_signal(signal.SIGTERM);child.wait(timeout=10)
    cancel_elapsed=time.monotonic()-began
finally:
    if child.poll() is None:os.killpg(child.pid,signal.SIGKILL);child.wait()
    log.close()
cancel_events=[json.loads(line) for line in (work/'cancel.log').read_text().splitlines()]
assert cancel_events[-1]['event']=='cancelled'
assert sum('Zeitstempel' in e.get('stage','') for e in cancel_events)>=2
assert not list((work/'cancel-results').glob('.nanotank-rife-*'))
assert not list((work/'cancel-results').glob('*.mov'))
pid=json.loads(marker.read_text())['pid'];stat=Path(f'/proc/{pid}/stat')
assert not stat.exists() or stat.read_text().rsplit(')',1)[1].split()[0]=='Z','probe descendant still running'

# Production input analysis is interval-bound; full audits remain allowed only
# for the short generated result. No input count_frames request is permitted.
source_calls=[c for c in calls if str(long) in c['argv'] and c['argv'][0]=='ffprobe']
assert all('-count_frames' not in c['argv'] for c in source_calls)
assert all('-read_intervals' in c['argv'] for c in source_calls if '-show_frames' in c['argv'])
report=dict(short_seconds=ts,long_seconds=tl,late_seconds=tt,eof_seconds=te,
            quantized_seconds=tq,offset_seconds=to,delayed_bframe_seconds=td,
            delayed_bframe_probe_attempts=d['probe_attempts'],delayed_bframe_guard=d['decode_guard_frames'],
            short_analyzed_frames=a['analyzed_frames'],long_analyzed_frames=b['analyzed_frames'],
            late_analyzed_frames=late['analyzed_frames'],exact_png_oracles=True,
            vfr_rejected=True,out_of_range_rejected=True,actual_rife=r,
            cancel_seconds=cancel_elapsed,cancel_heartbeats=True,source_calls=source_calls)
(work/'passed.json').write_text(json.dumps(report,indent=2)+'\n')
workspace.success()
print(f'PASS: bounded MKV range, exact non-keyframe cuts, EOF, 29.97 tick rounding, offsets, VFR rejection, actual 8x RIFE, audio and analysis cancellation. Reports: {workspace.report_path}',flush=True)
