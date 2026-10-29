#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Audit the actual shared AppImage, then export overlapping three-extension projects."""
import argparse
import base64
import copy
from fractions import Fraction
import hashlib
import json
import math
import os
from pathlib import Path
import re
import shlex
import subprocess
import sys
import xml.etree.ElementTree as ET
from workspace import Workspace

ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/'extensions/build'))
sys.path.insert(0,str(ROOT/'extensions/prototypes/rife'))
from mlt_overlay import inputs,sha,verified_install
from ffv1 import progressive_ffv1
from rife_ramp_oracle import audio_timing


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--image',type=Path,required=True)
    p.add_argument('--render-from',type=Path,help='Render immutable projects prepared by a successful earlier run')
    p.add_argument('--keep-for-review',action='store_true')
    a=p.parse_args()
    w=Workspace('integration','acceptance-exports' if a.render_from else 'acceptance',manual=a.keep_for_review)
    work=w.path;print('Workspace:',work,flush=True)
    clean=dict(os.environ)
    for k in list(clean):
        if k in ('LD_LIBRARY_PATH','LD_PRELOAD','QT_PLUGIN_PATH','QML2_IMPORT_PATH','QML_IMPORT_PATH','APPDIR') or k.startswith(('RIFE_SELFTEST','SCROLLTEXT_SELFTEST','SPEEDZOOM_SELFTEST','NANOTANK_')):clean.pop(k,None)
    def run(cmd,log=None,env=clean,timeout=900,cwd=ROOT):
        if log:
            with (work/log).open('wb') as f:return w.run(list(map(str,cmd)),env=env,cwd=cwd,stdout=f,stderr=f,check=True,timeout=timeout)
        try:return w.run(list(map(str,cmd)),env=env,cwd=cwd,capture_output=True,check=True,timeout=timeout)
        except subprocess.CalledProcessError as error:
            (work/'failed-command.log').write_bytes((error.stdout or b'')+(error.stderr or b''))
            raise
    if a.render_from:
        prepared=a.render_from.resolve();appdir=prepared/'squashfs-root'
    else:
        prepared=work
        run([a.image.resolve(),'--appimage-extract'],'extract.log',cwd=work)
        appdir=work/'squashfs-root'
    bundle=appdir/'usr/bin'
    manifest=json.loads((bundle/'nanotank-build.json').read_text())
    assert manifest['mlt_overlay']['inputs']==inputs()
    assert sha(bundle/'lib/mlt-7/libmltcore.so')==manifest['mlt_overlay']['module_sha256']
    assert sha(bundle/'bin/shotcut')==sha(ROOT/'build/integration-install/bin/shotcut')
    assert sha(bundle/'lib/mlt-7/libmltnanotank.so')==sha(ROOT/'build/integration-install/lib/mlt-7/libmltnanotank.so')
    env=dict(clean,QT_QPA_PLATFORM='offscreen',QT_QUICK_BACKEND='software',SDL_AUDIODRIVER='dummy',
             LD_LIBRARY_PATH=str(bundle/'lib'),MLT_REPOSITORY=str(bundle/'lib/mlt-7'),
             MLT_DATA=str(bundle/'share/mlt-7'),MLT_PROFILES_PATH=str(bundle/'share/mlt-7/profiles'),
             QT_PLUGIN_PATH=str(bundle/'lib/qt6'),QML2_IMPORT_PATH=str(bundle/'lib/qml'),
             XDG_CONFIG_HOME=str(work/'config'),XDG_DATA_HOME=str(work/'data'),XDG_CACHE_HOME=str(work/'cache'))
    def render(project,output,settings,log,extra=()):
        run([bundle/'bin/melt','-silent',project,*extra,'-consumer',f'avformat:{output}',
             'real_time=-1','threads=2',*settings],log,env,timeout=3600)
    def audio_hash(path):
        return run(['ffmpeg','-v','error','-i',path,'-map','0:a:0','-f','hash','-hash','sha256','-']).stdout.decode().strip()
    if a.render_from:
        reports=[]
        for label,fps,width,height,limit in [('1080p25',25,1920,1080,None),('1080p30',30,1920,1080,None),('1080p60',60,1920,1080,None),('4k25-6s',25,3840,2160,150)]:
            project=prepared/f'{label}.mlt'
            count=json.loads((prepared/'projects.json').read_text())[label]['frames'] if not limit else limit
            raw=work/f'{label}-raw.mkv';movie=work/f'{label}.mkv'
            extra=['in=0',f'out={limit-1}'] if limit else []
            render(project,raw,['vcodec=ffv1','pix_fmt=yuv422p','acodec=pcm_s24le','progressive=1'],f'{label}.log',extra)
            info=progressive_ffv1(raw,movie)
            frames=[f for f in info['frames'] if f['media_type']=='video']
            assert len(frames)==count and all(f['interlaced_frame']==0 for f in frames)
            stream=next(s for s in info['streams'] if s['codec_type']=='video')
            assert (stream['width'],stream['height'],stream['r_frame_rate'])==(width,height,f'{fps}/1')
            assert all(abs(float(f['best_effort_timestamp_time'])-i/fps)<.0011 for i,f in enumerate(frames))
            timing=audio_timing(info,count/fps)
            # Audio-only render removes image effects entirely, leaving the
            # exact same real ramp, two extra audio tracks and mix graph.
            audio=work/f'{label}.wav'
            render(project,audio,['vn=1','acodec=pcm_s24le','f=wav'],f'{label}-audio.log',extra)
            assert audio_hash(audio)==audio_hash(movie),'video effects changed mixed audio'
            hashes=run(['ffmpeg','-v','error','-i',movie,'-map','0:v:0','-f','framehash','-hash','sha256','-'],timeout=1800).stdout
            (work/f'{label}.framehash').write_bytes(hashes)
            assert len([v for v in hashes.splitlines() if v and not v.startswith(b'#')])==count
            # Shareable viewing copy; lossless master retained for comparisons.
            run(['ffmpeg','-v','error','-n','-i',movie,'-vf','scale=1280:720','-c:v','libx264','-preset','fast','-crf','17','-c:a','aac','-b:a','192k',work/f'{label}-review.mp4'],log=f'{label}-review.log',timeout=1800)
            for n in sorted(set([min(count-1,int(.6*fps)),min(count-1,int(1.4*fps)),min(count-1,134),min(count-1,135)])):
                run(['ffmpeg','-v','error','-n','-i',movie,'-vf',f'select=eq(n\\,{n}),scale=960:540','-frames:v','1',work/f'{label}-frame{n}.png'])
            reports.append(dict(label=label,frames=count,seconds=count/fps,video_sha256=sha(movie),audio=timing,audio_only_identical=True,complete_decode=True))
            print('PASS: export',label,count,'frames',flush=True)
        (work/'exports.json').write_text(json.dumps(reports,indent=2)+'\n')
        (work/'index.html').write_text('<!doctype html><meta charset="utf-8"><title>NanoTank Integrationsabnahme</title><style>body{background:#222;color:white;font:18px sans-serif}video{width:960px;max-width:100%}</style><h1>Gemeinsame Integrationsabnahme</h1><p>Sichtkopien; verlustfreie MKV-Master und Projektdateien separat erhalten. Visuelle Freigabe offen.</p>'+''.join(f'<h2>{r["label"]}</h2><video controls src="{r["label"]}-review.mp4"></video>' for r in reports))
    else:
        # Normal launcher smoke from the actual extracted artifact.
        version=run([appdir/'AppRun','--version'],env=dict(clean,APPDIR=str(appdir),SHOTCUT_NANOTANK_APPDATA=str(work/'version-appdata'),QT_QPA_PLATFORM='offscreen'))
        (work/'version.log').write_bytes(version.stdout+version.stderr)
        # Existing worker/menu/cache/cancel checks remain unchanged; exercise
        # the opt-in current blend/HTML cross-extension test in that same binary.
        combined=run([sys.executable,ROOT/'extensions/tests/integration.py','--bundle',bundle,'--acceptance','--gui-only','--keep-for-review'],log=None,timeout=900)
        (work/'combined-driver.log').write_bytes(combined.stdout+combined.stderr)
        combined_report=json.loads(combined.stdout);shared=Path(combined_report['work'])
        (work/'combined-report.json').write_text(json.dumps(combined_report,indent=2)+'\n')
        print('PASS: actual shared GUI/8x worker/cross-extension undo/reopen',shared,flush=True)
        source=shared/'source.mkv'
        # Additional complete RIFE cancellation/restart/cache/changed-target
        # regression using a fresh 25fps synthetic source. No quality settings reduced.
        source25=work/'rife-source25.mp4'
        run(['ffmpeg','-v','error','-n','-f','lavfi','-i','testsrc2=size=320x180:rate=25:duration=6','-f','lavfi','-i','sine=frequency=550:sample_rate=48000:duration=6','-c:v','libx264','-pix_fmt','yuv420p','-c:a','aac','-ac','2',source25])
        rife=run([sys.executable,ROOT/'extensions/tests/rife_gui.py','--source',source25,'--source-in','25','--source-frames','100','--bundle',bundle,'--gui-only','--keep-for-review'],timeout=1200)
        (work/'rife-driver.log').write_bytes(rife.stdout+rife.stderr)
        print('PASS: packaged RIFE cache/cancel/restart/undo/target collision',flush=True)
        run([sys.executable,ROOT/'extensions/tests/mlt_package_regression.py','--image',a.image.resolve()],'package-regression.log',timeout=900)
        print('PASS: AppImage frame 134/135 -> source 204/205 and both pitch audios',flush=True)
        native=work/'native';native.mkdir()
        for exe,arguments in [('extension_speedzoom_blend',[bundle/'lib/mlt-7']),('extension_scrolltext_html',[native,bundle/'lib/mlt-7'])]:
            run([ROOT/'build/integration-sdk/extensions'/exe,*arguments],exe+'.log',env)
        # Audit actual installed timeremap frame identities against exact sums
        # of MLT's own evaluated curve values, not equal-looking scene images.
        src=ROOT/'.local-sdk/sources/mlt-0926a754fcb85b0a1a61a89c56e2a03ff3ea8270/src'
        probe=work/'time-probe'
        run(['cc','-std=gnu11','-O2','-I'+str(src),'-I'+str(ROOT/'.local-sdk/mlt-config/src/framework'),ROOT/'extensions/tests/rife_time_probe.c','-L'+str(bundle/'lib'),'-lmlt-7','-lm','-o',probe])
        audits={};profiles={}
        for fps in (25,30,60):
            brake=round(.8*fps);accelerate=fps
            result=run([probe,'200/1',f'{fps}/1','8',brake,accelerate,4*fps,'0'],env=dict(env,RIFE_TIME_TRACE='1'))
            (work/f'mapping-{fps}.csv').write_bytes(result.stdout)
            rows={int(v.split(',')[0]):int(v.split(',')[-1]) for v in result.stdout.decode().splitlines() if not v.startswith('#')}
            speeds={int(v.split(',')[0]):Fraction(float.fromhex(v.split(',')[1])) for v in result.stderr.decode().splitlines() if re.fullmatch(r'\d+,-?0x[0-9a-f.]+p[+-]\d+',v)}
            assert len(rows)==len(speeds)
            total=Fraction(0);errors=[]
            for n in sorted(rows):
                value=total*200/fps;expected=value.numerator//value.denominator
                if rows[n]!=expected:errors.append(n)
                total+=speeds[n]
            assert not errors,(fps,errors)
            if fps==25:assert [rows[134],rows[135]]==[204,205]
            audits[fps]=dict(frames=len(rows),errors=errors,intended_repeats=sum(rows[n]==rows[n-1] for n in range(1,len(rows))))
            profiles[fps]=(len(rows),f'0c=1;{brake-1}=0.125;{len(rows)-accelerate}c=0.125;{len(rows)-1}=1')
        (work/'frame-mapping.json').write_text(json.dumps(audits,indent=2)+'\n')
        # The known immutable real 8x result is used at its native resolution.
        reference=ET.parse(ROOT/'test-work/rife/gui-qcm31skj/ramp-pitch0.mlt').getroot().find('chain')
        cache=Path(reference.find("property[@name='resource']").text)
        cache_manifest=json.loads(cache.with_suffix('.json').read_text())
        assert sha(cache)==cache_manifest['output_sha256']
        (work/'rife-reference.json').write_text(json.dumps(dict(cache=str(cache),sha256=sha(cache),report=cache_manifest['report']),indent=2)+'\n')
        # Two explicit audio tracks in addition to the real ramp's audio.
        for hz in (220,880):
            run(['ffmpeg','-v','error','-n','-f','lavfi','-i',f'sine=frequency={hz}:sample_rate=48000:duration=27','-af','volume=0.25','-c:a','pcm_s24le','-ac','2',work/f'tone{hz}.wav'])
        html_source=(shared/'credits.html').read_text()
        html_import=next(p.text for p in ET.parse(shared/'combined.mlt').iter('property') if p.get('name')=='scrolltext.html')
        presets=json.loads((ROOT/'extensions/tests/approved-warp-v2/manifest.json').read_text())['presets']
        def prop(parent,values):
            for k,v in values.items():ET.SubElement(parent,'property',name=k).text=str(v)
        def create(label,fps,width,height):
            count,mapping=profiles[fps]
            root=ET.Element('mlt',LC_NUMERIC='C',version='7.41.0',producer='main_bin',title='Shotcut NanoTank integration acceptance')
            ET.SubElement(root,'profile',description=label,width=str(width),height=str(height),progressive='1',sample_aspect_num='1',sample_aspect_den='1',display_aspect_num='16',display_aspect_den='9',frame_rate_num=str(fps),frame_rate_den='1',colorspace='709')
            mainbin=ET.SubElement(root,'playlist',id='main_bin');prop(mainbin,{'xml_retain':1})
            black=ET.SubElement(root,'producer',id='black',**{'in':'0','out':str(count-1)});prop(black,{'mlt_service':'color','resource':'0','length':count,'eof':'pause'})
            background=ET.SubElement(root,'playlist',id='background');ET.SubElement(background,'entry',producer='black',**{'in':'0','out':str(count-1)})
            def ramp(identifier):
                chain=copy.deepcopy(reference);chain.set('id',identifier);chain.set('out',str(count-1));chain.find("property[@name='length']").text=str(count)
                link=chain.find('link');link.set('id',identifier+'-map');link.find("property[@name='length']").text=str(count);link.find("property[@name='speed_map']").text=mapping;link.find("property[@name='pitch']").text='1'
                root.append(chain)
            ramp('rife')
            normal=ET.SubElement(root,'chain',id='normal30');prop(normal,{'mlt_service':'avformat','resource':source,'audio_index':-1})
            for hz in (220,880):
                audio=ET.SubElement(root,'chain',id=f'audio{hz}');prop(audio,{'mlt_service':'avformat','resource':work/f'tone{hz}.wav','video_index':-1})
            scale=width/320
            def scaled(text):
                return re.sub(r'(font-size:|letter-spacing:)([0-9.]+)(px|pt)',lambda m:m[1]+str(float(m[2])*scale)+m[3],text)
            text=ET.SubElement(root,'producer',id='credits',**{'in':'0','out':str(count-1)})
            prop(text,{'mlt_service':'nanotank_scrolltext','resource':'<producer>','length':count,'scrolltext.version':1,'scrolltext.html':scaled(html_import),'scrolltext.import.original':scaled(html_source),'scrolltext.import.bytes':base64.b64encode(scaled(html_source).encode()).decode(),'scrolltext.direction':'up','scrolltext.speed':200*width/1920,'scrolltext.loop':0,'scrolltext.shadow.enabled':1,'scrolltext.shadow.opacity':.7,'scrolltext.shadow.color':'#000000','scrolltext.shadow.blur':4,'scrolltext.shadow.offset_x':3,'scrolltext.shadow.offset_y':3})
            phases=[]
            for i,(second,preset,blend) in enumerate([(.2,'gentle',0),(.8,'reference',3),(1.4,'extreme',5),(5,'reference',8),(12,'extreme',12),(24.8,'reference',0)]):
                start=round(second*fps);length=round(.48*fps);length=min(length,count-start)
                ramp(f'rife-zoom{i}')
                for side,producer,begin in [('a',f'rife-zoom{i}',start),('b','normal30',0)]:
                    playlist=ET.SubElement(root,'playlist',id=f'z{i}{side}');ET.SubElement(playlist,'entry',producer=producer,**{'in':str(begin),'out':str(begin+length-1)})
                tractor=ET.SubElement(root,'tractor',id=f'zoom{i}',**{'in':'0','out':str(length-1)});prop(tractor,{'shotcut:transition':1})
                ET.SubElement(tractor,'track',producer=f'z{i}a',hide='audio');ET.SubElement(tractor,'track',producer=f'z{i}b',hide='audio')
                transition=ET.SubElement(tractor,'transition',**{'in':'0','out':str(length-1)})
                values={f'warp_{k}':v for k,v in presets[preset].items() if k not in ('switch','tile_extent')}
                prop(transition,dict(mlt_service='speedzoom_transition',a_track=0,b_track=1,speedzoom_version=2,switch_point=.5,warp_style='ae-warp-v2',warp_preset='custom' if blend else preset,warp_blend_frames=blend,**values))
                phases.append(dict(start=start,length=length,preset=preset,blend=blend,producer=f'zoom{i}'))
            tracks=[]
            for identifier,name,kind in [('a220','A1 Musik','audio'),('a880','A2 Sync','audio'),('v1','V1 RIFE 8x','video'),('v2','V2 SpeedZoom','video'),('v3','V3 ScrollText','video')]:
                playlist=ET.SubElement(root,'playlist',id=identifier);prop(playlist,{f'shotcut:{kind}':1,'shotcut:name':name})
                if identifier=='v2':
                    position=0
                    for phase in phases:
                        if phase['start']>position:ET.SubElement(playlist,'blank',length=str(phase['start']-position))
                        ET.SubElement(playlist,'entry',producer=phase['producer'],**{'in':'0','out':str(phase['length']-1)})
                        position=phase['start']+phase['length']
                    if position<count:ET.SubElement(playlist,'blank',length=str(count-position))
                else:ET.SubElement(playlist,'entry',producer={'a220':'audio220','a880':'audio880','v1':'rife','v3':'credits'}[identifier],**{'in':'0','out':str(count-1)})
                tracks.append(identifier)
            tractor=ET.SubElement(root,'tractor',id='tractor',**{'in':'0','out':str(count-1)})
            prop(tractor,{'shotcut':1,'shotcut:projectAudioChannels':2,'shotcut:processingMode':'Native8Cpu','shotcut:projectFolder':0})
            ET.SubElement(tractor,'track',producer='background')
            for identifier in tracks:ET.SubElement(tractor,'track',producer=identifier,hide='video' if identifier.startswith('a') else 'audio' if identifier in ('v2','v3') else 'none')
            for index in (1,2,3):prop(ET.SubElement(tractor,'transition'),{'mlt_service':'mix','a_track':0,'b_track':index,'always_active':1,'sum':1})
            for index in (3,4,5):
                values={'mlt_service':'qtblend','a_track':0,'b_track':index,'disable':0,'distort':0}
                if index==4:values['rect']=f'{width*.56} {height*.04} {width*.42} {height*.42} 0.9'
                prop(ET.SubElement(tractor,'transition'),values)
            path=work/f'{label}.mlt';ET.ElementTree(root).write(path,encoding='utf-8',xml_declaration=True)
            return dict(frames=count,fps=fps,size=[width,height],phases=phases)
        projects={label:create(label,fps,width,height) for label,fps,width,height in [('1080p25',25,1920,1080),('1080p30',30,1920,1080),('1080p60',60,1920,1080),('4k25-6s',25,3840,2160)]}
        (work/'projects.json').write_text(json.dumps(projects,indent=2)+'\n')
        # Actual project open, playback, save and second process reopen, German settings.
        for i,project in enumerate((work/'1080p25.mlt',work/'playback0/reopened.mlt')):
            dest=work/f'playback{i}';dest.mkdir();data=dest/'appdata';data.mkdir()
            (data/'shotcut.ini').write_text('language=de\n[player]\noldVideoOutput=true\nprofile=atsc_1080p_25\n')
            playenv=dict(env,NANOTANK_INTEGRATION_SELFTEST='1',NANOTANK_INTEGRATION_ACCEPTANCE='1',NANOTANK_INTEGRATION_WORK=str(dest),NANOTANK_PLAYBACK_PROJECT=str(project),SHOTCUT_WATCHDOG='1')
            run([bundle/'bin/shotcut','--appdata',data,'--noupgrade'],f'playback{i}.log',playenv,timeout=120)
            result=json.loads((dest/'playback.json').read_text());assert result['position']>120 and result['displayed_frames']>0
            assert (dest/'reopened.mlt').is_file()
            log=(data/'shotcut-log.txt').read_text();assert 'language "de"' in log or 'language de' in log
        # Parameter equality after two real UI saves, ignoring generated IDs/bookkeeping.
        def signature(path):
            tree=ET.parse(path)
            profile=tree.find('profile');fps=Fraction(int(profile.get('frame_rate_num')),int(profile.get('frame_rate_den')))
            def canonical(key,value):
                if key=='speed_map':
                    keys=[]
                    for item in value.split(';'):
                        pos,v=item.split('=');mode='c' if pos.endswith('c') else '';pos=pos.rstrip('c')
                        if ':' in pos:
                            h,m,s=map(Fraction,pos.split(':'));pos=str(round((3600*h+60*m+s)*fps))
                        keys.append((int(pos),mode,float(v)))
                    return repr(keys)
                if re.fullmatch(r'[+-]?(?:\d+(?:\.\d*)?|\.\d+)(?:[eE][+-]?\d+)?',value or ''):return repr(float(value))
                return value
            nodes=[]
            for node in tree.iter():
                props={p.get('name'):p.text for p in node.findall('property')}
                effect={k:v for k,v in props.items() if k.startswith(('warp_','scrolltext.')) or k in ('speed_map','switch_point','speedzoom_version','pitch')}
                if effect:nodes.append(sorted((k,canonical(k,v)) for k,v in effect.items()))
            return sorted(nodes)
        assert signature(work/'1080p25.mlt')==signature(work/'playback1/reopened.mlt')
        (work/'package.json').write_text(json.dumps(dict(image=str(a.image.resolve()),image_sha256=sha(a.image),manifest=manifest,modules={p.name:sha(p) for p in [bundle/'lib/mlt-7/libmltnanotank.so',bundle/'lib/mlt-7/libmltcore.so']},prepared=True,shared_project=str(shared)),indent=2)+'\n')
        launcher=f'#!/bin/sh\nset -eu\nunset NANOTANK_INTEGRATION_SELFTEST NANOTANK_INTEGRATION_ACCEPTANCE RIFE_SELFTEST SPEEDZOOM_SELFTEST SCROLLTEXT_SELFTEST\nexport APPDIR={shlex.quote(str(appdir))}\nexport SHOTCUT_NANOTANK_APPDATA={shlex.quote(str(work/"manual-appdata"))}\nexec {shlex.quote(str(appdir/"AppRun"))} "$@"\n'
        manual=work/'manual-appdata';manual.mkdir();(manual/'shotcut.ini').write_text('language=de\n[player]\noldVideoOutput=true\n')
        (work/'open-review.sh').write_text(launcher);(work/'open-review.sh').chmod(0o755)
        print('PASS: projects, playback, two UI reloads and all effect parameters',flush=True)
    w.success();print('Reports:',w.report_path,flush=True)


if __name__=='__main__':main()
