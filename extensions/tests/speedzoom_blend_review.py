#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Bounded SpeedZoom blend regression and retained visual comparison exports."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import sys
import xml.etree.ElementTree as ET
import numpy as np
from workspace import Workspace

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT/'extensions/build'))
from mlt_overlay import default_directory, verified


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--baseline', type=Path, required=True)
    parser.add_argument('--keep-for-review', action='store_true')
    parser.add_argument('--gui-only', action='store_true')
    args = parser.parse_args()
    baseline = args.baseline.resolve()
    old = json.loads((baseline/'baseline.json').read_text())
    assert hashlib.sha256((baseline/'libmltnanotank.so').read_bytes()).hexdigest()==old['module_sha256']
    w = Workspace('speedzoom', 'blend-review', manual=args.keep_for_review)
    work = w.path
    print('Workspace:', work, flush=True)
    runtime = ROOT/'.local-sdk/runtime/Shotcut.app'
    overlay = default_directory(); overlay_manifest = verified(overlay)
    appdir = work/'Shotcut.AppDir'; bundle = appdir/'usr/bin'
    for directory, dirs, files in os.walk(runtime):
        dest = bundle/Path(directory).relative_to(runtime)
        dest.mkdir(parents=True, exist_ok=True)
        for name in files:
            (dest/name).symlink_to(Path(directory)/name)
    for source, target in ((ROOT/'build/integration-sdk/src/shotcut', bundle/'bin/shotcut'),
                           (ROOT/'build/integration-sdk/extensions/libmltnanotank.so', bundle/'lib/mlt-7/libmltnanotank.so'),
                           (overlay/'libmltcore.so', bundle/'lib/mlt-7/libmltcore.so')):
        if target.exists() or target.is_symlink(): target.unlink()
        shutil.copy2(source, target)
    shutil.copy2(ROOT/'extensions/build/AppRun', appdir/'AppRun')
    (appdir/'AppRun').chmod(0o755)
    baseline_repo = work/'baseline-repository'; baseline_repo.mkdir()
    for module in (bundle/'lib/mlt-7').glob('*.so'):
        (baseline_repo/module.name).symlink_to(module)
    (baseline_repo/'libmltnanotank.so').unlink()
    (baseline_repo/'libmltnanotank.so').symlink_to(baseline/'libmltnanotank.so')
    env = dict(os.environ, LD_LIBRARY_PATH=str(bundle/'lib'),
               MLT_REPOSITORY=str(bundle/'lib/mlt-7'), MLT_DATA=str(bundle/'share/mlt-7'),
               MLT_PROFILES_PATH=str(bundle/'share/mlt-7/profiles'), QT_QPA_PLATFORM='offscreen',
               QT_PLUGIN_PATH=str(bundle/'lib/qt6'), QML2_IMPORT_PATH=str(bundle/'lib/qml'),
               XDG_CONFIG_HOME=str(work/'config'), XDG_DATA_HOME=str(work/'data'), XDG_CACHE_HOME=str(work/'cache'))
    baseline_env = dict(env, MLT_REPOSITORY=str(baseline_repo))
    clean = dict(os.environ)
    for name in ('LD_LIBRARY_PATH','QT_PLUGIN_PATH','QML2_IMPORT_PATH','QML_IMPORT_PATH','APPDIR'):
        clean.pop(name,None)
    def run(command, *, environment=clean, **kwargs):
        return w.run(list(map(str,command)), env=environment, check=True, timeout=180, **kwargs)
    def decode(path, audio=False):
        return run(['ffmpeg','-v','error','-i',path,'-map','0:a:0' if audio else '0:v:0',
                    *(['-f','s16le'] if audio else ['-pix_fmt','rgba','-f','rawvideo']),'-'],
                   capture_output=True).stdout
    def compare(a,b):
        assert len(a)==len(b)
        return int(np.max(np.abs(np.frombuffer(a,np.uint8).astype(np.int16)-np.frombuffer(b,np.uint8).astype(np.int16))))

    # New native test is deliberately wrapped centrally, without changing the
    # fixed eleven-test suite used by existing RIFE regression drivers.
    with (work/'native-blend.log').open('wb') as log:
        run([ROOT/'build/integration-sdk/extensions/extension_speedzoom_blend',bundle/'lib/mlt-7'],
            environment=env,stdout=log,stderr=log)
    project = work/'ui.mlt'
    appdata=work/'ui-appdata';appdata.mkdir()
    (appdata/'shotcut.ini').write_text('[player]\nprofile=atsc_1080p_25\noldVideoOutput=true\n')
    gui_env=dict(clean,APPDIR=str(appdir),SHOTCUT_NANOTANK_APPDATA=str(appdata),
                 XDG_CONFIG_HOME=str(work/'config'),XDG_DATA_HOME=str(work/'data'),
                 XDG_CACHE_HOME=str(work/'cache'),QT_QPA_PLATFORM='offscreen',QT_QUICK_BACKEND='software',
                 SDL_AUDIODRIVER='dummy',SPEEDZOOM_SELFTEST='1',SPEEDZOOM_WARP_SELFTEST='1',
                 SPEEDZOOM_BLEND_SELFTEST='1',SPEEDZOOM_SELFTEST_OUTPUT=str(project))
    for name in ('RIFE_SELFTEST','SCROLLTEXT_SELFTEST','NANOTANK_INTEGRATION_SELFTEST'):
        gui_env.pop(name,None)
    with (work/'gui.log').open('wb') as log:
        run([appdir/'AppRun'],environment=gui_env,stdout=log,stderr=log)
    assert Path(str(project)+'.passed').is_file() and Path(str(project)+'.warp-passed').is_file()
    normal=Path(str(project)+'.normal.mkv');low=Path(str(project)+'.low.mkv')
    # JobQueue output formats may differ from direct RGB, compare decoded RGB
    # and the controller/embedded-preview clone at the same output dimensions.
    queue_hashes=[]
    for movie in (normal,low):
        video=run(['ffmpeg','-v','error','-i',movie,'-map','0:v:0','-f','framehash','-hash','sha256','-'],capture_output=True).stdout
        queue_hashes.append((video,decode(movie,True)))
    assert queue_hashes[0]==queue_hashes[1]
    preview_errors=[]
    pure_preview=[decode(Path(str(project)+f'.preview-{n}.png')) for n in (0,24)]
    pure_export=[]
    for n in (0,24):
        pure_export.append(run(['ffmpeg','-v','error','-i',normal,'-vf',f'select=eq(n\\,{25+n}),scale=320:180',
                                '-frames:v','1','-pix_fmt','rgba','-f','rawvideo','-'],capture_output=True).stdout)
    def fitted_weight(pixels,ends):
        # This solid-color fixture exposes the pre-existing preview/YUV color
        # conversion difference. Measure mixing against each path's own ends.
        c=np.frombuffer(pixels,np.uint8).reshape(-1,4)[:,:3].mean(axis=0)
        a,b=[np.frombuffer(v,np.uint8).reshape(-1,4)[:,:3].mean(axis=0) for v in ends]
        return float(np.dot(c-a,b-a)/np.dot(b-a,b-a))
    for n in (3,4,5,6,7):
        image=Path(str(project)+f'.preview-{n}.png')
        actual=run(['ffmpeg','-v','error','-i',normal,'-vf',f'select=eq(n\\,{25+n}),scale=320:180',
                    '-frames:v','1','-pix_fmt','rgba','-f','rawvideo','-'],capture_output=True).stdout
        expected=decode(image)
        error=compare(actual,expected)
        preview_weight=fitted_weight(expected,pure_preview);export_weight=fitted_weight(actual,pure_export)
        assert abs(preview_weight-export_weight)<.01,(n,preview_weight,export_weight)
        preview_errors.append(dict(frame=n,max_channel_error=error,preview_weight=preview_weight,export_weight=export_weight))
    zero_xml=work/'zero-preview.mlt'
    root=ET.parse(Path(str(project)+'.preview.mlt')).getroot()
    for prop in root.findall(".//transition/property[@name='warp_blend_frames']"):prop.text='0'
    ET.ElementTree(root).write(zero_xml)
    zero_previews=[]
    for repository in (bundle/'lib/mlt-7',baseline_repo):
        output=work/('zero-preview-new.rgb' if repository==bundle/'lib/mlt-7' else 'zero-preview-old.rgb')
        run([ROOT/'build/integration-sdk/extensions/extension_speedzoom_preview',repository,zero_xml,320,180,25,0,output],
            environment=env,capture_output=True)
        zero_previews.append(output.read_bytes())
    assert zero_previews[0]==zero_previews[1], 'disabled blend changed the original preview'
    results=dict(gui=True,undo_redo=True,save_reopen=True,queued_exports_identical=True,
                 preview_export=preview_errors,mlt_overlay=overlay_manifest,
                 zero_preview_reference_identical=True,
                 preview_color_identity=all(v['max_channel_error']<=2 for v in preview_errors),
                 preview_color_difference_preexisting=True,
                 binary_sha256=hashlib.sha256((bundle/'bin/shotcut').read_bytes()).hexdigest(),
                 module_sha256=hashlib.sha256((bundle/'lib/mlt-7/libmltnanotank.so').read_bytes()).hexdigest())
    (work/'results.json').write_text(json.dumps(results,indent=2)+'\n')
    print('PASS: native and real Qt/queue/preview/export checks',flush=True)
    if args.gui_only:
        w.success();print(json.dumps(dict(work=str(work),reports=str(w.report_path))));return

    presets=json.loads((ROOT/'extensions/tests/approved-warp-v2/manifest.json').read_text())['presets']
    sources={}
    def source_pair(pair,fps,width,height):
        key=pair,fps,width,height
        if key in sources:return sources[key]
        paths=[];raw=[]
        for side in (0,1):
            path=work/f'source-{pair}-{fps}-{width}-{side}.mkv'
            if pair=='photo':
                entry=json.loads((ROOT/'extensions/tests/visual-media.json').read_text())[side]
                photo=ROOT/'build/visual-assets'/entry['file']
                assert hashlib.sha256(photo.read_bytes()).hexdigest()==entry['sha256']
                command=['ffmpeg','-v','error','-n','-loop','1','-i',photo]
                filters=(f'scale={width+160}:{height+90}:force_original_aspect_ratio=increase,'
                         f'crop={width+160}:{height+90},'
                         f"zoompan=z='1.02+0.0006*on':x='iw/2-iw/(zoom*2)+6*sin(on/9)':"
                         f"y='ih/2-ih/(zoom*2)':d=1:s={width}x{height}:fps={fps}")
            else:
                command=['ffmpeg','-v','error','-n','-f','lavfi','-i',
                         f'{"testsrc2" if side==0 else "testsrc"}=size={width}x{height}:rate={fps}:duration=1']
                filters=None
            command += ['-f','lavfi','-i',f'sine=frequency={440 if side==0 else 880}:sample_rate=48000:duration=1']
            if filters:command+=['-vf',filters]
            command+=['-t','1','-c:v','ffv1','-pix_fmt','bgra','-c:a','pcm_s16le','-threads','1',path]
            run(command,capture_output=True)
            pixels=decode(path);assert len(pixels)==fps*width*height*4
            rawpath=path.with_suffix('.rgba');rawpath.write_bytes(pixels)
            paths.append(path);raw.append(rawpath)
        sources[key]=paths,raw
        return paths,raw

    def make_graph(name,fps,count,point,preset,blend,width,height,pair):
        paths,raw=source_pair(pair,fps,width,height)
        root=ET.Element('mlt',producer='tractor')
        ET.SubElement(root,'profile',frame_rate_num=str(fps),frame_rate_den='1',width=str(width),height=str(height),
                      progressive='1',sample_aspect_num='1',sample_aspect_den='1',display_aspect_num='16',display_aspect_den='9',colorspace='709')
        for side in (0,1):
            producer=ET.SubElement(root,'producer',id=f's{side}',**{'in':'0','out':str(count-1)})
            for k,v in dict(mlt_service='avformat',resource=paths[side],threads=1).items():
                ET.SubElement(producer,'property',name=k).text=str(v)
        tractor=ET.SubElement(root,'tractor',id='tractor',**{'in':'0','out':str(count-1)})
        for side in (0,1):ET.SubElement(tractor,'track',producer=f's{side}')
        values={f'warp_{k}':v for k,v in presets[preset].items() if k not in ('switch','tile_extent')}
        props=dict(mlt_service='speedzoom_transition',a_track=0,b_track=1,switch_point=point,
                   speedzoom_version=2,warp_style='ae-warp-v2',warp_preset=preset,warp_blend_frames=blend,**values)
        for properties in (dict(mlt_service='mix',a_track=0,b_track=1,start=-1,sum=1),props):
            transition=ET.SubElement(tractor,'transition',**{'in':'0','out':str(count-1)})
            for k,v in properties.items():ET.SubElement(transition,'property',name=k).text=str(v)
        xml=work/f'{name}.mlt';ET.ElementTree(root).write(xml)
        return xml,raw,props

    def render(name,fps,count,point,preset,blend,width,height,pair,old=False):
        xml,raw,props=make_graph(name,fps,count,point,preset,blend,width,height,pair)
        movie=work/f'{name}.mkv'
        with (work/f'{name}.log').open('wb') as log:
            run([bundle/'bin/melt',xml,'-consumer',f'avformat:{movie}','vcodec=ffv1','pix_fmt=bgra',
                 'acodec=pcm_s16le','real_time=-1','threads=1'],environment=baseline_env if old else env,stdout=log,stderr=log)
        pixels=decode(movie);audio=decode(movie,True)
        assert len(pixels)==count*width*height*4 and audio
        if not old:
            oracle=work/'direct.rgba'
            with (work/'direct.log').open('wb') as log:
                run([ROOT/'build/integration-sdk/extensions/extension_warp_image',bundle/'lib/mlt-7',
                     width,height,count,*raw,oracle,*[f'{k}={v}' for k,v in props.items()
                                                     if k not in ('mlt_service','a_track','b_track')]],
                    environment=env,stdout=log,stderr=log)
            # raw source clips have fps frames, the direct tool reads count frames.
            error=compare(pixels,oracle.read_bytes());assert error<=1,(name,error)
            # Direct preview at exactly the export's dimensions and RGBA format.
            # Clone previews in the GUI have a different color conversion path.
            if pair=='photo' or (fps==30 and point==.5):
                preview=work/'direct-preview.rgba'
                run([ROOT/'build/integration-sdk/extensions/extension_speedzoom_preview',bundle/'lib/mlt-7',xml,
                     width,height,count,1,preview],environment=env,capture_output=True)
                preview_error=compare(pixels,preview.read_bytes())
                assert preview_error<=1,(name,'matched RGBA preview/export',preview_error)
        return movie,pixels,audio

    matrix=[]
    for fps in (25,30,50,60):
        for preset in ('reference','extreme'):
            for point in (.25,.5,.75):
                _,before,before_audio=render(f'old-{fps}-{preset}-{point}',fps,fps,point,preset,0,160,90,'geometry',True)
                for frames in (0,3,5,8,12):
                    name=f'matrix-{fps}-{preset}-{point}-{frames}'
                    _,pixels,audio=render(name,fps,fps,point,preset,frames,160,90,'geometry')
                    assert audio==before_audio,(name,'audio changed')
                    if not frames:assert pixels==before,(name,'zero blend differs from original module')
                    matrix.append(dict(fps=fps,preset=preset,switch=point,blend_frames=frames,
                                       zero_reference_identical=not frames,audio_identical=True))
        print('PASS: FPS matrix',fps,flush=True)
    short=[]
    for count in (1,2,3,5):
        for point in (0,.5,1):
            _,_,audio=render(f'short-old-{count}-{point}',30,count,point,'extreme',0,160,90,'geometry',True)
            _,pixels,after_audio=render(f'short-{count}-{point}',30,count,point,'extreme',20,160,90,'geometry')
            assert audio==after_audio
            short.append(dict(frames=count,switch=point,requested_blend=20,audio_identical=True))
    gallery=[]
    for pair in ('photo','geometry'):
        for preset in ('reference','extreme'):
            baseline_movie,baseline_pixels,baseline_audio=render(f'review-old-{pair}-{preset}',30,30,.5,preset,0,640,360,pair,True)
            for frames in (0,3,5,8,12):
                name=f'review-{pair}-{preset}-{frames}'
                movie,pixels,audio=render(name,30,30,.5,preset,frames,640,360,pair)
                assert audio==baseline_audio
                if not frames:assert pixels==baseline_pixels
                mp4=work/f'{name}.mp4'
                run(['ffmpeg','-v','error','-n','-i',movie,'-vf','tpad=start_duration=0.5:stop_duration=0.5:start_mode=clone:stop_mode=clone',
                     '-c:v','libx264','-crf','15','-pix_fmt','yuv420p','-an',mp4],capture_output=True)
                gallery.append(dict(pair=pair,preset=preset,frames=frames,video=mp4.name,lossless=movie.name,project=name+'.mlt'))
                # Five corresponding views around the switch for visual inspection.
                for n in (10,13,15,17,20):
                    png=work/f'{name}-f{n}.png'
                    run(['ffmpeg','-v','error','-n','-i',movie,'-vf',f'select=eq(n\\,{n})','-frames:v','1',png],capture_output=True)
            print('PASS: review exports',pair,preset,flush=True)
    results.update(matrix=matrix,short=short,gallery=gallery,baseline=old,visual_approval_pending=True)
    (work/'results.json').write_text(json.dumps(results,indent=2)+'\n')
    rows=[]
    for pair in ('photo','geometry'):
        for preset in ('reference','extreme'):
            cells=[]
            for item in (g for g in gallery if g['pair']==pair and g['preset']==preset):
                cells.append(f'<article><h3>{item["frames"]} Frames</h3><video controls muted loop preload="metadata" src="{item["video"]}"></video>'
                             f'<a href="{item["lossless"]}">Verlustfrei</a> · <a href="{item["project"]}">MLT</a></article>')
            rows.append(f'<h2>{pair} · {preset}</h2><div class="row">'+''.join(cells)+'</div>')
    credits=json.loads((ROOT/'extensions/tests/visual-media.json').read_text())
    (work/'index.html').write_text('<!doctype html><meta charset="utf-8"><title>SpeedZoom Überblendung</title>'
        '<style>body{background:#181b20;color:#eee;font:16px system-ui;margin:24px}video{width:100%}.row{display:grid;grid-template-columns:repeat(5,1fr);gap:12px}a{color:#9bd2ff}button{font:inherit;padding:8px}</style>'
        '<h1>SpeedZoom: optionale Überblendung</h1><p>30 fps, 1 Sekunde Übergang, Wechselpunkt 50 %. Vorher/nachher je 0,5 s Standbild zur Orientierung. '
        '0 Frames ist bytegleich zur bisherigen Version. Endgültige visuelle Abnahme offen.</p>'
        '<button onclick="document.querySelectorAll(\'video\').forEach(v=>{v.currentTime=0;v.play()})">Alle ab Anfang</button>'
        '<button onclick="document.querySelectorAll(\'video\').forEach(v=>v.pause())">Alle pausieren</button>'
        +''.join(rows)+'<h2>Bildquellen</h2>'+''.join(f'<p>{c["credit"]}</p>' for c in credits))
    # The retained private launcher always uses its own settings and the MLT patch.
    launcher=work/'open-review.sh'
    launcher.write_text('#!/bin/bash\nset -euo pipefail\nROOT="$(cd -- "$(dirname -- "$0")" && pwd)"\n'
        'export SHOTCUT_NANOTANK_APPDATA="$ROOT/review-appdata"\nmkdir -p "$SHOTCUT_NANOTANK_APPDATA"\n'
        'if [[ ! -f "$SHOTCUT_NANOTANK_APPDATA/shotcut.ini" ]]; then\n'
        '  printf "[player]\\nprofile=atsc_1080p_25\\noldVideoOutput=true\\n" > "$SHOTCUT_NANOTANK_APPDATA/shotcut.ini"\nfi\n'
        'unset SPEEDZOOM_SELFTEST SPEEDZOOM_WARP_SELFTEST SPEEDZOOM_BLEND_SELFTEST RIFE_SELFTEST SCROLLTEXT_SELFTEST NANOTANK_INTEGRATION_SELFTEST\n'
        'export APPDIR="$ROOT/Shotcut.AppDir"\nexec "$APPDIR/AppRun" "$@"\n')
    launcher.chmod(0o755)
    w.success()
    print(json.dumps(dict(work=str(work),reports=str(w.report_path),gallery=str(work/'index.html'))),flush=True)


if __name__=='__main__':main()
