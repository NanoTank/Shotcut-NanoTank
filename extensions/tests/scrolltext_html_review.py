#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""HTML import, real Qt regression and complete retained comparison exports."""
import argparse
import hashlib
import html
import json
import math
import os
from pathlib import Path
import shutil
import sys
import xml.etree.ElementTree as ET
from workspace import Workspace

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT/'extensions/build'))
from mlt_overlay import default_directory, verified


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--keep-for-review', action='store_true')
    parser.add_argument('--browser', action='store_true', help='Requires permission to run headless Chrome outside sandbox')
    args = parser.parse_args()
    w = Workspace('scrolltext', 'html-review', manual=args.keep_for_review)
    work = w.path
    print('Workspace:', work, flush=True)
    runtime = ROOT/'.local-sdk/runtime/Shotcut.app'
    build = ROOT/'build/integration-sdk'
    gui = work/'gui'; bundle = gui/'bundle'
    for directory, dirs, files in os.walk(runtime):
        dest = bundle/Path(directory).relative_to(runtime); dest.mkdir(parents=True, exist_ok=True)
        for name in files: (dest/name).symlink_to(Path(directory)/name)
    overlay = default_directory(); verified(overlay)
    target = bundle/'lib/mlt-7/libmltcore.so'; target.unlink(); shutil.copy2(overlay/'libmltcore.so', target)
    target = bundle/'lib/mlt-7/libmltnanotank.so'
    if target.exists() or target.is_symlink(): target.unlink()
    shutil.copy2(build/'extensions/libmltnanotank.so', target)
    env = dict(os.environ, QT_QPA_PLATFORM='offscreen',
               LD_LIBRARY_PATH=str(runtime/'lib'), QT_PLUGIN_PATH=str(runtime/'lib/qt6'),
               MLT_DATA=str(runtime/'share/mlt-7'), MLT_PROFILES_PATH=str(runtime/'share/mlt-7/profiles'))
    clean = dict(os.environ)
    for name in ('LD_LIBRARY_PATH', 'QT_PLUGIN_PATH', 'QML2_IMPORT_PATH', 'APPDIR'):
        clean.pop(name, None)
    for name in list(clean):
        if name.startswith(('SCROLLTEXT_SELFTEST', 'SPEEDZOOM_SELFTEST', 'RIFE_SELFTEST')):
            clean.pop(name)
    def run(command, log=None, environment=clean, **kwargs):
        if log:
            with (work/log).open('wb') as stream:
                return w.run(list(map(str, command)), env=environment, check=True, timeout=300,
                             stdout=stream, stderr=stream, **kwargs)
        return w.run(list(map(str, command)), env=environment, check=True, timeout=300,
                     capture_output=True, **kwargs)
    # The SDK repository uses /work container symlinks; use this host-local
    # private union instead, including the unchanged verified core overlay.
    run([build/'extensions/extension_scrolltext_html',work,bundle/'lib/mlt-7'], 'native-html.log',env)
    print('PASS: native HTML import/diagnostics/formatting', flush=True)
    run([sys.executable,ROOT/'extensions/tests/scrolltext_e2e.py','--output',gui,
         '--application','--phase1b','--motion','--html-optimization',
         '--compare-review',ROOT/'build/scrolltext-phase1c-final'], 'gui-driver.log')
    assert (gui/'shotcut.mlt.passed').is_file()
    assert any('PASS: HTML loss notices/' in p.read_text() for p in gui.glob('appdata-*/shotcut-log.txt'))
    print('PASS: real Qt HTML/paste/provenance/undo/reopen/trim/queue, motion FPS matrix and accepted project reference', flush=True)
    runtime_env = dict(env, LD_LIBRARY_PATH=str(bundle/'lib'), MLT_REPOSITORY=str(bundle/'lib/mlt-7'))
    cases=json.loads((work/'html-results.json').read_text())
    def graph(name,content,direction='up',loop=False,shadow=False,length=None):
        measured = next(v for v in cases if v['case']==name)
        seconds = (640+measured['ticker_width'])/300 if direction=='left' else (480+measured['height'])/120
        count = length or math.ceil(seconds*30)+2
        root=ET.Element('mlt',producer='text')
        ET.SubElement(root,'profile',frame_rate_num='30',frame_rate_den='1',width='640',height='480',
                      progressive='1',sample_aspect_num='1',sample_aspect_den='1',display_aspect_num='4',display_aspect_den='3',colorspace='709')
        producer=ET.SubElement(root,'producer',id='text',**{'in':'0','out':str(count-1)})
        properties=dict(mlt_service='nanotank_scrolltext',resource='<producer>',length=count,
                        **{'scrolltext.html':content,'scrolltext.direction':direction,
                           'scrolltext.speed':300 if direction=='left' else 120,'scrolltext.loop':int(loop),
                           'scrolltext.gap':70,'scrolltext.shadow.enabled':int(shadow),
                           'scrolltext.shadow.color':'#2040ff','scrolltext.shadow.opacity':.7,
                           'scrolltext.shadow.offset_x':-5,'scrolltext.shadow.offset_y':5,'scrolltext.shadow.blur':4})
        for key,value in properties.items():ET.SubElement(producer,'property',name=key).text=str(value)
        return root,count
    exports=[]
    for case in cases:
        name=case['case']
        for direction in ('up','left'):
            for version in ('before','import'):
                stem=f'{name}-{direction}-{version}'
                root,count=graph(name,(work/f'{name}-{version}.html').read_text(),direction)
                project=work/f'{stem}.mlt';ET.ElementTree(root).write(project)
                movie=work/f'{stem}.mkv'
                run([bundle/'bin/melt','-silent',project,'-consumer',f'avformat:{movie}',
                     'vcodec=ffv1','pix_fmt=bgra','an=1','real_time=-1','threads=1'],f'{stem}.log',runtime_env)
                # Decode every frame. Both ends must have fully transparent alpha.
                pixels=run(['ffmpeg','-v','error','-i',movie,'-pix_fmt','rgba','-f','rawvideo','-']).stdout
                frame_bytes=640*480*4
                assert len(pixels)==count*frame_bytes,(stem,len(pixels),count)
                assert not any(pixels[3:frame_bytes:4]) and not any(pixels[-frame_bytes+3::4]),stem
                exports.append(dict(name=stem,frames=count,transparent_ends=True,sha256=hashlib.sha256(pixels).hexdigest()))
                mp4=work/f'{stem}.mp4'
                # Flatten alpha for browsers without changing the lossless master.
                run(['ffmpeg','-v','error','-n','-i',movie,'-vf','format=rgb24',
                     '-c:v','libx264','-crf','16','-pix_fmt','yuv420p','-an',mp4],f'{stem}-view.log')
            before=exports[-2];after=exports[-1]
            if name=='supported':assert before['sha256']==after['sha256'],(name,direction)
        print('PASS: complete before/after exports',name,flush=True)
    # Existing shadow/loop behavior applied to newly imported semantic HTML.
    root,count=graph('semantic',(work/'semantic-import.html').read_text(),'left',True,True,180)
    project=work/'semantic-shadow-loop.mlt';ET.ElementTree(root).write(project)
    movie=work/'semantic-shadow-loop.mkv'
    run([bundle/'bin/melt','-silent',project,'-consumer',f'avformat:{movie}',
         'vcodec=ffv1','pix_fmt=bgra','an=1','real_time=-1','threads=1'],'semantic-shadow-loop.log',runtime_env)
    decoded=run(['ffmpeg','-v','error','-i',movie,'-pix_fmt','rgba','-f','rawvideo','-']).stdout
    assert len(decoded)==count*640*480*4 and any(decoded[-640*480*4+3::4])
    run(['ffmpeg','-v','error','-n','-i',movie,'-vf','format=rgb24','-c:v','libx264','-crf','16','-pix_fmt','yuv420p',work/'semantic-shadow-loop.mp4'])
    browsers=[]
    if args.browser:
        for case in cases:
            name=case['case']
            source=(work/f'{name}.html').read_text()
            # Fixture-only reset: Qt intentionally uses a zero document margin.
            source='<style>html,body{margin:0;background:transparent}</style>'+source
            comparison=work/f'{name}-browser-source.html';comparison.write_text(source)
            run(['/opt/google/chrome/chrome','--headless','--disable-gpu','--no-first-run',
                 '--no-default-browser-check','--disable-background-networking',
                 f'--user-data-dir={work}/browser-{name}',f'--screenshot={work}/{name}-browser.png',
                 '--window-size=640,480','--force-device-scale-factor=1','--default-background-color=00000000',
                 '--hide-scrollbars',comparison.as_uri()],f'{name}-browser.log')
            assert (work/f'{name}-browser.png').is_file()
            browsers.append(name)
    rows=[]
    for case in cases:
        name=case['case'];losses=', '.join(case['losses']) or 'keine erkannten Importverluste'
        pictures=[f'{name}-browser.png'] if args.browser else []
        pictures += [f'{name}-qt-source.png',f'{name}-before.png',f'{name}-after.png']
        rows.append(f'<h2>{name}</h2><p>{html.escape(losses)}</p><div class="images">'+''.join(
            f'<figure><figcaption>{p}</figcaption><img src="{p}"></figure>' for p in pictures)+'</div>')
        for direction in ('up','left'):
            rows.append(f'<h3>{direction}</h3>'+''.join(f'<figure><figcaption>{version}</figcaption><video controls loop src="{name}-{direction}-{version}.mp4"></video></figure>' for version in ('before','import')))
    (work/'index.html').write_text('<!doctype html><meta charset="utf-8"><title>ScrollText HTML-Import</title>'
        '<style>body{background:#202020;color:white;font:16px sans-serif}figure{display:inline-block;margin:8px}img,video{width:480px;background:#333}figcaption{max-width:480px}.images{display:flex;flex-wrap:wrap}</style>'
        '<h1>ScrollText: HTML-Importvergleich</h1><p>Browser / direktes Qt-Ausgangsdokument / bisheriger Import / neuer Import. '
        'Browserunterschiede sind keine pauschalen Importfehler. Videos sind Sichtkopien auf Schwarz; MKV-Master behalten Alpha. '
        'Endgültige visuelle Abnahme offen.</p>'+''.join(rows)+'<h2>Neuer Import mit nativem Schatten und Loop</h2><video controls loop src="semantic-shadow-loop.mp4"></video>')
    result=dict(native=True,gui=True,cases=cases,exports=exports,browser_screenshots=browsers,
                semantic_shadow_loop_frames=count,manual_approval_pending=True)
    (work/'results.json').write_text(json.dumps(result,indent=2)+'\n')
    print('PASS. Gallery:',work/'index.html',flush=True)
    w.success()
    print('Reports:',w.report_path,flush=True)


if __name__=='__main__':main()
