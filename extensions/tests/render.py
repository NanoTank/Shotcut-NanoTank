#!/usr/bin/python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Real AE-Warp exports against the frozen native oracle; independently compare audio."""
import argparse,json,os,subprocess,xml.etree.ElementTree as ET
from pathlib import Path
from workspace import Workspace
ROOT=Path(__file__).resolve().parents[2]
parser=argparse.ArgumentParser()
parser.add_argument('--bundle',type=Path)
parser.add_argument('--build',type=Path)
parser.add_argument('--smoke-size',help='One five-frame extreme export, e.g. 1920x1080')
parser.add_argument('--review',action='store_true',help='Generate checked review media and hold until approval')
args=parser.parse_args()
bundle=args.bundle.resolve() if args.bundle else None
build=(args.build or ROOT/('build/integration-sdk' if bundle else 'build/local')).resolve()
if args.review and args.smoke_size:parser.error('--review needs the complete export matrix')
workspace=Workspace('speedzoom','render-smoke' if args.smoke_size else 'render',manual=args.review)
work=workspace.path
(work/'results.json').write_text('[]\n')
ffmpeg=bundle/'ffmpeg' if bundle else Path('/usr/bin/ffmpeg')
melt=bundle/'bin/melt' if bundle else Path('/usr/bin/melt')
module=bundle/'lib/mlt-7' if bundle else build/'extensions'
repository=module if bundle else build/'extensions/repository'
env=dict(os.environ,MLT_REPOSITORY=str(repository),MLT_DATA=str(bundle/'share/mlt-7') if bundle else '/usr/share/mlt-7',MLT_PROFILES_PATH=str(bundle/'share/mlt-7/profiles') if bundle else '/usr/share/mlt-7/profiles',QT_QPA_PLATFORM='offscreen',XDG_CONFIG_HOME=str(work/'config'),XDG_DATA_HOME=str(work/'data'),XDG_CACHE_HOME=str(work/'cache'))
for key in ('LD_LIBRARY_PATH','QT_PLUGIN_PATH','QML2_IMPORT_PATH','QML_IMPORT_PATH'):env.pop(key,None)
if bundle:
 env['LD_LIBRARY_PATH']=str(bundle/'lib')
 env['QT_PLUGIN_PATH']=str(bundle/'lib/qt6')
 env['QML2_IMPORT_PATH']=str(bundle/'lib/qml')
# The portable launcher computes paths using host readlink/dirname before it
# installs its own library path. Do not expose bundled libsystemd to those tools.
ffmpeg_env=dict(env);ffmpeg_env.pop('LD_LIBRARY_PATH',None)
if not bundle:ffmpeg_env=env
version=workspace.run([str(ffmpeg),'-version'],env=ffmpeg_env,stdout=subprocess.PIPE,check=True).stdout
(work/'ffmpeg-version.txt').write_bytes(version)
def run(command,**kwargs):
 command=list(map(str,command))
 return workspace.run(command,env=ffmpeg_env if command[0]==str(ffmpeg) else env,check=True,stdin=subprocess.DEVNULL,**kwargs)
def decode(path,kind):
 command=[ffmpeg,'-v','error','-i',path]
 command+=['-map','0:v:0','-pix_fmt','rgba','-f','rawvideo','-'] if kind=='video' else ['-map','0:a:0','-f','s16le','-']
 return workspace.run(list(map(str,command)),env=ffmpeg_env,stdout=subprocess.PIPE,check=True).stdout
presets=json.loads((ROOT/'extensions/tests/approved-warp-v2/manifest.json').read_text())['presets']
w,h=map(int,args.smoke_size.split('x')) if args.smoke_size else (160,90)
assert w>0 and h>0
framebytes=w*h*4
fps_values=(30,) if args.smoke_size else (25,30,50,60)
source_duration=5/30 if args.smoke_size else 2
source_cache={};audio_cache={}
for fps in fps_values:
 for side in ('a','b'):
  target=work/f'{side}-{fps}.mkv'
  run([ffmpeg,'-v','error','-y','-f','lavfi','-i',f'{"testsrc2" if side=="a" else "testsrc"}=size={w}x{h}:rate={fps}:duration={source_duration}','-f','lavfi','-i',f'sine=frequency={440 if side=="a" else 880}:sample_rate=48000:duration={source_duration}','-c:v','ffv1','-pix_fmt','bgra','-c:a','pcm_s16le',target])
  source_cache[fps,side]=decode(target,'video')
def export(name,fps,count,point,properties,service='speedzoom_transition'):
 root=ET.Element('mlt',producer='tractor')
 ET.SubElement(root,'profile',frame_rate_num=str(fps),frame_rate_den='1',width=str(w),height=str(h),progressive='1',sample_aspect_num='1',sample_aspect_den='1',display_aspect_num='16',display_aspect_den='9',colorspace='709')
 for side in ('a','b'):
  producer=ET.SubElement(root,'producer',id=side,**{'in':'0','out':str(count-1)})
  for k,v in {'mlt_service':'avformat','resource':str(work/f'{side}-{fps}.mkv'),'threads':'1'}.items():ET.SubElement(producer,'property',name=k).text=v
 tractor=ET.SubElement(root,'tractor',id='tractor',**{'in':'0','out':str(count-1)})
 for side in ('a','b'):ET.SubElement(tractor,'track',producer=side)
 for kind in ('mix',service):
  t=ET.SubElement(tractor,'transition',**{'in':'0','out':str(count-1)})
  props=dict(mlt_service=kind,a_track='0',b_track='1')
  props.update(dict(start='-1',sum='1') if kind=='mix' else dict(switch_point=str(point),**properties))
  for k,v in props.items():ET.SubElement(t,'property',name=k).text=str(v)
 xml=work/f'{name}.mlt';ET.ElementTree(root).write(xml)
 target=work/f'{name}.mkv'
 with (work/f'{name}.log').open('wb') as log:
  run([melt,xml,'-consumer',f'avformat:{target}','vcodec=ffv1','pix_fmt=bgra','acodec=pcm_s16le','real_time=-1','threads=1'],stdout=log,stderr=subprocess.STDOUT,timeout=45)
 video=decode(target,'video');audio=decode(target,'audio')
 assert len(video)==count*framebytes,(name,'incomplete video',len(video))
 assert audio,(name,'missing audio samples')
 # The normal MLT baseline may emit silence for one/two-frame source windows.
 # Require exact baseline identity there; longer tone fixtures must be audible.
 if count>2:assert any(audio),(name,'silent audio')
 return video,audio
def properties(settings):return dict(warp_style='ae-warp-v2',speedzoom_version='2',**{'warp_'+k:v for k,v in settings.items() if k not in ('switch','tile_extent')})
cases=[]
for fps in fps_values:
 count=round(fps*26/30)
 for name,settings in presets.items():cases.append((f'{fps}-{name}',fps,count,.5,properties(settings)))
 custom=dict(presets['reference'],a_start=.8,a_end=6,b_start=.2,b_end=1.2,blur=.6,warp=.7,edge='clamp')
 cases.append((f'{fps}-custom',fps,count,.25,properties(custom)))
for count in (1,2,3):cases.append((f'short-{count}',30,count,.5,properties(presets['extreme'])))
for point in (0,1):cases.append((f'switch-{point}',30,26,point,properties(presets['reference'])))
for blur in (0,.85):cases.append((f'migrate-{blur}',30,26,.75,dict(speedzoom_version=1,zoom=4.5,motion_blur=blur)))
if args.smoke_size:cases=[('30-extreme',30,5,.5,properties(presets['extreme']))]
results=[]
for name,fps,count,point,props in cases:
 key=fps,count
 if key not in audio_cache:
  _,audio_cache[key]=export(f'audio-baseline-{fps}-{count}',fps,count,point,{},'luma')
 video,audio=export(name,fps,count,point,props)
 assert audio==audio_cache[key],(name,'video transition changed audio')
 rawpaths=[work/f'oracle-{side}.rgba' for side in ('a','b','output')]
 for side,path in zip(('a','b'),rawpaths):path.write_bytes(source_cache[fps,side][:count*framebytes])
 command=[build/'extensions/extension_warp_oracle',module,w,h,count,*rawpaths,f'switch_point={point}']+[f'{k}={v}' for k,v in props.items()]
 # The driver defaults to explicit v2; clear that marker for legacy fixtures.
 if 'warp_style' not in props:command.append('warp_style=legacy')
 run(command,stdout=subprocess.PIPE,stderr=subprocess.PIPE,timeout=45)
 expected=rawpaths[2].read_bytes();assert len(expected)==len(video)
 maximum=max(abs(a-b) for a,b in zip(expected,video))
 assert maximum<=1,(name,'frozen export oracle mismatch',maximum)
 for path in rawpaths:path.unlink()
 results.append(dict(name=name,fps=fps,frames=count,switch=point,max_channel_error=maximum,audio_identical=True))
 (work/'results.json').write_text(json.dumps(results,indent=2)+'\n')
 print('PASS',name,'frozen oracle max',maximum,'audio identical',flush=True)
print('PASS:',len(results),'real moving-video/audio exports;',w,'x',h,'FPS',fps_values,flush=True)
if args.review:
 import sys
 workspace.run([sys.executable,str(ROOT/'extensions/tests/visual.py'),'--input-run',str(work),
                *(['--bundle',str(bundle)] if bundle else [])],check=True)
workspace.success()
print('Workspace:',work,'Reports:',workspace.report_path,'Review retained:',args.review)
