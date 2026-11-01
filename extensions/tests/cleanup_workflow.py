#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Independent result-view, freshness and MLT compatibility checks for Phase 2C."""
import argparse,hashlib,json,os,shutil,subprocess,sys
from pathlib import Path
from workspace import Workspace
ROOT=Path(__file__).resolve().parents[2]
p=argparse.ArgumentParser(description=__doc__);p.add_argument('--legacy-fixtures',required=True,type=Path);p.add_argument('--vfr-fixtures',required=True,type=Path);p.add_argument('--gallery',required=True,type=Path);p.add_argument('--bundle',type=Path);p.add_argument('--worker',type=Path);p.add_argument('--checker',type=Path);p.add_argument('--keep-for-review',action='store_true');a=p.parse_args()
w=Workspace('framerepair','phase2c',manual=a.keep_for_review);work=w.path;r=(a.bundle or ROOT/'.local-sdk/runtime/Shotcut.app').resolve()
checker=(a.checker or ROOT/'build/integration-sdk/extensions/nanotank-cleanup-verify').resolve();worker=(a.worker or ROOT/'extensions/cleanup/framerepair_worker.py').resolve();results=[]
# The packaged repository is self-contained. A build-tree check reuses only
# the already-qualified MLT modules, never another application's settings.
repository=r/'lib/mlt-7'
if not a.bundle:repository=ROOT/'test-work/framerepair/gui-yy9af6i4/squashfs-root/usr/bin/lib/mlt-7'
env=dict(os.environ,LD_LIBRARY_PATH=str(r/'lib'),MLT_REPOSITORY=str(repository),MLT_DATA=str(r/'share/mlt-7'),MLT_PROFILES_PATH=str(r/'share/mlt-7/profiles'))
def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()
def execute(command,source,output,frame=0,ok=True):
 command=[sys.executable,worker,command,'--input',source,'--output',output,'--frame',str(frame),'--cache',work/'cache','--ffmpeg',r/'bin/ffmpeg','--ffprobe',r/'bin/ffprobe','--libdir',r/'lib']
 proc=w.run(list(map(str,command)),capture_output=True,timeout=180);events=[json.loads(line) for line in proc.stdout.splitlines()]
 assert bool(proc.returncode==0)==ok,events
 return events[-1].get('result',events[-1])
def check(name,source,output,rate=(25,1),vfr=False,expect=None):
 manifest=json.loads(Path(str(output)+'.framerepair.json').read_text());video=manifest['analysis']['video'];audio=[s for s in manifest['analysis']['streams'] if s['codec_type']=='audio']
 spec=dict(source=str(source.resolve()),output=str(output.resolve()),source_sha256=sha(source),output_sha256=sha(output),fps_num=rate[0],fps_den=rate[1],width=video['width'],height=video['height'],stream=video['index'],audio_streams=len(audio),audio_rate=int(audio[0]['sample_rate']) if audio else 0,audio_channels=audio[0]['channels'] if audio else 0,vfr=vfr,experimental=False)
 request=work/(name+'.json');request.write_text(json.dumps(spec))
 proc=w.run([str(checker),str(request)],env=env,capture_output=True,timeout=240);events=[json.loads(line) for line in proc.stdout.splitlines()];assert proc.returncode==0,events
 result=events[-1]['result'];assert events[-1]['progress']==100
 if expect is not None:assert result['timeline_allowed']==expect,result
 if vfr:assert not result['timeline_allowed'],result
 assert result['checked_frames']==result['source_length'] and result['checked_frames']>0
 (work/(name+'-result.json')).write_text(json.dumps(result,indent=2));results.append(dict(case=name,**result));return spec,result
legacy=a.legacy_fixtures.resolve();vfr=a.vfr_fixtures.resolve();gallery=a.gallery.resolve()
source=legacy/'50-to-25.avi';output=legacy/'50-to-25-repair-1.mkv'
_,regular=check('regular-50-at-25',source,output,expect=True);assert regular['images_equal'] and not regular['audio_differences']
# Different consumer grids can change image selection even for a CFR result.
source=legacy/'h264-rgb.mp4';output=legacy/'h264-rgb-repaired.mkv'
check('regular-60-at-30',source,output,(30,1),expect=True)
_,mismatch=check('regular-60-at-25',source,output,(25,1));assert not mismatch['images_equal'] and not mismatch['timeline_allowed']
# Real original-picture oracle: result viewer decodes the actual output file.
view=execute('result-view',source,output,1);assert view['index']==1 and view['output_frame']==0
assert Path(view['original']).read_bytes()==Path(view['proposed']).read_bytes()
validated=execute('validate-result',source,output);assert validated['source_sha256']==sha(source) and validated['output_sha256']==sha(output)
assert validated['output_size']==output.stat().st_size
results.append(dict(case='actual-result-view-and-fresh-validation',output_frame=view['output_frame'],same_pixels=True))
# Existing Phase-2A mappings use the ideal rational CFR schedule. A viewer
# must instead select by the actual Matroska PTS at sub-millisecond boundaries.
view=execute('result-view',legacy/'30-to-24.nut',legacy/'30-to-24-repair-1.mkv',5)
assert view['output_frame']==3,('Viewer used ideal schedule instead of native PTS',view)
results.append(dict(case='result-view-native-container-clock',original_frame=5,actual_output_frame=3))
source=gallery/'01_einzelne_unregelmaessige/01_original.mp4';output=gallery/'01_einzelne_unregelmaessige/02_repariert.mp4'
for rate in ((25,1),(30,1),(50,1)):
 _,report=check('irregular-vfr-at-'+str(rate[0]),source,output,rate,vfr=True,expect=False)
 assert report['different_frames']>0
view=execute('result-view',source,output,11);assert view['retained_source_frame']==10
assert Path(view['original']).read_bytes()==Path(view['proposed']).read_bytes()
results.append(dict(case='vfr-result-view-native-pts',source_frame=11,held_source_frame=10))
source=vfr/'aac-long-markers.mp4';output=vfr/'aac-long-markers-repair1.mp4'
check('ntsc-long-vfr-at-30000-1001',source,output,(30000,1001),vfr=True,expect=False)
# Stale/corrupt output is rejected, using only this run's own copies.
copy=work/'corrupt.mp4';shutil.copy2(output,copy)
for suffix in ('.framerepair.json','.frames.jsonl'):shutil.copy2(Path(str(output)+suffix),Path(str(copy)+suffix))
with copy.open('r+b') as file:file.truncate(copy.stat().st_size//2)
execute('validate-result',source,copy,ok=False);results.append(dict(case='stale-result-rejected',source_unchanged=True))
# No-repair control: identical files at distinct paths must match, including seek audio.
source=legacy/'60-to-30.mkv';control=work/'control.mkv';shutil.copy2(source,control)
manifest=json.loads((legacy/'60-to-30-repair-1.mkv.framerepair.json').read_text());manifest['analysis']['source_sha256']=sha(source)
Path(str(control)+'.framerepair.json').write_text(json.dumps(manifest))
spec,result=check('identical-control',source,control,expect=True);assert not result['audio_differences'] and not result['audio_seek_differences']
# Cancellation owns the full helper process group and writes no media.
fourk=legacy/'4k.mkv';copy4k=work/'control4k.mkv';shutil.copy2(fourk,copy4k)
info=json.loads(w.run(list(map(str,[r/'bin/ffprobe','-v','error','-show_streams','-of','json',fourk])),env=env,capture_output=True,check=True,timeout=60).stdout)
video=next(s for s in info['streams'] if s['codec_type']=='video')
Path(str(copy4k)+'.framerepair.json').write_text(json.dumps(dict(analysis=dict(video=video,streams=info['streams']))))
check('4k-identical-native-raster',fourk,copy4k,(60,1),expect=True)
spec.update(source=str(fourk),output=str(copy4k),source_sha256=sha(fourk),output_sha256=sha(copy4k),width=3840,height=2160,fps_num=60,fps_den=1,audio_streams=0)
request=work/'cancel.json';request.write_text(json.dumps(spec))
try:w.run([str(checker),str(request)],env=env,capture_output=True,timeout=.001)
except subprocess.TimeoutExpired:pass
else:raise AssertionError('Helper cancellation did not interrupt')
results.append(dict(case='compatibility-cancellation',owned_descendants_stopped=True))
(work/'result.json').write_text(json.dumps(dict(cases=len(results),results=results,checker_sha256=sha(checker),worker_sha256=sha(worker)),indent=2));print(json.dumps(dict(work=str(work),reports=str(w.report_path),cases=len(results)),indent=2));w.success()
