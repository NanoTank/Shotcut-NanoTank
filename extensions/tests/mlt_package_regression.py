#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Verify the actual AppImage payload, native frame choice and baseline audio."""
import argparse
import copy
import json
import os
from pathlib import Path
import sys
import xml.etree.ElementTree as ET
from workspace import Workspace

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT/'extensions/build'))
from mlt_overlay import inputs, sha


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--image', type=Path, required=True)
    p.add_argument('--expected-binary', type=Path, help='Optional installed Shotcut binary to compare')
    a = p.parse_args()
    image = a.image.resolve()
    w = Workspace('rife', 'mlt-package')
    with (w.path/'extract.log').open('wb') as log:
        w.run([str(image), '--appimage-extract'], cwd=w.path, stdout=log, stderr=log, check=True, timeout=120)
    appdir = w.path/'squashfs-root'
    bundle = appdir/'usr/bin'
    manifest = json.loads((bundle/'nanotank-build.json').read_text())
    overlay = manifest['mlt_overlay']
    assert overlay['inputs']==inputs()
    assert sha(bundle/'lib/mlt-7/libmltcore.so')==overlay['module_sha256']
    if a.expected_binary:
        assert sha(bundle/'bin/shotcut')==sha(a.expected_binary)
    env = dict(os.environ, QT_QPA_PLATFORM='offscreen', QT_QUICK_BACKEND='software',
               APPDIR=str(appdir), SHOTCUT_NANOTANK_APPDATA=str(w.path/'appdata'),
               SDL_AUDIODRIVER='dummy', XDG_CONFIG_HOME=str(w.path/'config'),
               XDG_DATA_HOME=str(w.path/'data'), XDG_CACHE_HOME=str(w.path/'cache'))
    for key in ('LD_LIBRARY_PATH','QT_PLUGIN_PATH','QML2_IMPORT_PATH','RIFE_SELFTEST',
                'SPEEDZOOM_SELFTEST','SCROLLTEXT_SELFTEST','NANOTANK_INTEGRATION_SELFTEST'):
        env.pop(key,None)
    result = w.run([str(appdir/'AppRun'), '--appdata', str(w.path/'appdata'), '--version'],
                   env=env, capture_output=True, check=True, timeout=60)
    (w.path/'version.log').write_bytes(result.stdout+result.stderr)
    render_env = dict(env, LD_LIBRARY_PATH=str(bundle/'lib'),
                      MLT_REPOSITORY=str(bundle/'lib/mlt-7'),MLT_DATA=str(bundle/'share/mlt-7'),
                      MLT_PROFILES_PATH=str(bundle/'share/mlt-7/profiles'),
                      QT_PLUGIN_PATH=str(bundle/'lib/qt6'))
    source = w.path/'synthetic-200fps.mkv'
    w.run(['ffmpeg', '-v', 'error', '-f', 'lavfi', '-i', 'nullsrc=s=160x90:r=200:d=5',
           '-f', 'lavfi', '-i', 'sine=frequency=440:sample_rate=48000:duration=5',
           '-vf', 'geq=lum=16+mod(N\\,200):cb=128:cr=128', '-c:v', 'ffv1',
           '-c:a', 'pcm_s16le', str(source)], capture_output=True, check=True, timeout=60)
    root = ET.Element('mlt', producer='ramp')
    ET.SubElement(root, 'profile', width='160', height='90', progressive='1', sample_aspect_num='1',
                  sample_aspect_den='1', display_aspect_num='16', display_aspect_den='9',
                  frame_rate_num='25', frame_rate_den='1', colorspace='709')
    chain = ET.SubElement(root, 'chain', id='source', out='642')
    for name, value in {'resource': str(source), 'mlt_service': 'avformat-novalidate', 'length': '643',
                        'meta.media.frame_rate_num': '200', 'meta.media.frame_rate_den': '1',
                        'video_index': '0', 'audio_index': '1'}.items():
        ET.SubElement(chain, 'property', name=name).text = value
    link = ET.SubElement(chain, 'link', **{'in': '0'})
    for name, value in {'mlt_service': 'timeremap', 'length': '643', 'image_mode': 'nearest',
                        'pitch': '0', 'speed_map': '0c=1;19=0.125;618c=0.125;642=1'}.items():
        ET.SubElement(link, 'property', name=name).text = value
    playlist = ET.SubElement(root, 'playlist', id='ramp')
    ET.SubElement(playlist, 'entry', producer='source', out='642')
    def render(xml, name, settings, environment=render_env):
        output=w.path/name
        with (w.path/(name+'.log')).open('wb') as log:
            w.run([str(bundle/'bin/melt'),str(xml),'-consumer',f'avformat:{output}',
                   'real_time=-1','threads=1',*settings],env=environment,
                  stdout=log,stderr=log,check=True,timeout=180)
        return output
    def hashes(path, audio=False):
        data=w.run(['ffmpeg','-v','error','-i',str(path),'-map','0:a:0' if audio else '0:v:0',
                    *([] if audio else ['-pix_fmt','yuv422p']),
                    '-f','hash' if audio else 'framehash','-hash','sha256','-'],
                   capture_output=True,check=True,timeout=120).stdout.decode()
        return data.strip() if audio else [line.split(',')[-1].strip() for line in data.splitlines() if not line.startswith('#')]
    xml=w.path/'actual.mlt';ET.ElementTree(root).write(xml)
    movie=render(xml,'actual.mkv',['vcodec=ffv1','pix_fmt=yuv422p','an=1'])
    actual=hashes(movie)
    assert len(actual)==643 and actual[134]!=actual[135]
    native=ET.Element('mlt',producer='samples')
    profile=copy.deepcopy(root.find('profile'));profile.set('frame_rate_num','200');native.append(profile)
    chain=ET.SubElement(native,'chain',id='source')
    ET.SubElement(chain,'property',name='resource').text=root.find("chain/property[@name='resource']").text
    ET.SubElement(chain,'property',name='mlt_service').text='avformat'
    playlist=ET.SubElement(native,'playlist',id='samples')
    for frame in (204,205):
        ET.SubElement(playlist,'entry',producer='source',**{'in':str(frame),'out':str(frame)})
    native_xml=w.path/'native.mlt';ET.ElementTree(native).write(native_xml)
    native_frames=hashes(render(native_xml,'native.mkv',['vcodec=ffv1','pix_fmt=yuv422p','an=1']))
    assert actual[134:136]==native_frames
    repository=w.path/'baseline-repository';repository.mkdir()
    for module in (bundle/'lib/mlt-7').glob('*.so'):
        (repository/module.name).symlink_to(module)
    (repository/'libmltcore.so').unlink()
    (repository/'libmltcore.so').symlink_to(ROOT/'.local-sdk/runtime/Shotcut.app/lib/mlt-7/libmltcore.so')
    baseline_env=dict(render_env,MLT_REPOSITORY=str(repository))
    audio=[]
    for pitch in (0,1):
        root.find("chain/link/property[@name='pitch']").text=str(pitch)
        ET.ElementTree(root).write(xml)
        settings=['vn=1','acodec=pcm_s24le','f=wav']
        patched=render(xml,f'pitch{pitch}.wav',settings)
        baseline=render(xml,f'baseline-pitch{pitch}.wav',settings,baseline_env)
        digest=hashes(patched,True)
        assert digest==hashes(baseline,True), f'baseline audio differs, pitch={pitch}'
        audio.append(dict(pitch=pitch,baseline_identical=True,audio_hash=digest))
    report=dict(image=image.name,image_sha256=sha(image),overlay=overlay,
                binary_sha256=sha(bundle/'bin/shotcut'),
                package_launcher_version=result.stdout.decode(errors='replace').strip(),
                frames=643,output_134_135=[204,205],audio=audio)
    (w.path/'package-regression.json').write_text(json.dumps(report,indent=2)+'\n')
    w.success()
    print(json.dumps(dict(reports=str(w.report_path),frames=643,baseline_audio_identical_both_pitch_modes=True)))


if __name__=='__main__':
    main()
