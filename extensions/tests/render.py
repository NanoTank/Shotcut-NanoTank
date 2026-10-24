#!/usr/bin/python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Real MLT/FFmpeg render oracle. Artifacts remain under build/render-test."""
import argparse
import json
import math
import os
from pathlib import Path
import subprocess
import xml.etree.ElementTree as ET

parser = argparse.ArgumentParser()
parser.add_argument('--bundle', type=Path)
parser.add_argument('--build', type=Path, default=Path('build/local'))
args = parser.parse_args()
ROOT = Path(__file__).resolve().parents[2]
BUNDLE = args.bundle.resolve() if args.bundle else None
BUILD = (ROOT/args.build).resolve()
WORK = ROOT/'build/render-package' if BUNDLE else ROOT/'build/render-local'
WORK.mkdir(parents=True,exist_ok=True)
env=dict(os.environ,MLT_REPOSITORY=str(BUNDLE/'lib/mlt-7' if BUNDLE else BUILD/'extensions/repository'),
         MLT_DATA=str(BUNDLE/'share/mlt-7') if BUNDLE else '/usr/share/mlt-7',
         MLT_PROFILES_PATH=str(BUNDLE/'share/mlt-7/profiles') if BUNDLE else '/usr/share/mlt-7/profiles',
         QT_QPA_PLATFORM='offscreen',
         XDG_CONFIG_HOME=str(ROOT/'appdata/render/config'),
         XDG_DATA_HOME=str(ROOT/'appdata/render/data'),
         XDG_CACHE_HOME=str(ROOT/'appdata/render/cache'))
for name in ['LD_LIBRARY_PATH','QT_PLUGIN_PATH','QML2_IMPORT_PATH']:
    env.pop(name,None)
if BUNDLE:
    env['LD_LIBRARY_PATH']=str(BUNDLE/'lib')
    env['QT_PLUGIN_PATH']=str(BUNDLE/'lib/qt6')
FFMPEG = str(BUNDLE/'ffmpeg') if BUNDLE else 'ffmpeg'
MELT=BUNDLE/'bin/melt' if BUNDLE else Path('/usr/bin/melt')

def run(args, **kwargs):
    return subprocess.run([str(x) for x in args], check=True, stdout=subprocess.PIPE,
                          stderr=subprocess.PIPE, stdin=subprocess.DEVNULL, **kwargs).stdout

for name, color, frequency in [('a', 'red', 440), ('b', 'blue', 880)]:
    run([FFMPEG, '-v', 'error', '-y', '-f', 'lavfi', '-i',
         f'color=c={color}:s=160x90:r=25:d=2', '-f', 'lavfi', '-i',
         f'sine=frequency={frequency}:sample_rate=48000:duration=2',
         '-c:v', 'ffv1', '-c:a', 'pcm_s16le', WORK / f'{name}.mkv'])

def render(service, point, frames=25, zoom=3, fps=25, blur=0, rgb=False):
    tag = f'{service}-{point}-{frames}-{zoom}-{fps}-blur{blur}' + ('-rgb' if rgb else '')
    mlt = ET.Element('mlt', producer='tractor')
    ET.SubElement(mlt, 'profile', frame_rate_num=str(fps), frame_rate_den='1',
                  width='160', height='90', progressive='1', sample_aspect_num='1',
                  sample_aspect_den='1', display_aspect_num='16', display_aspect_den='9', colorspace='709')
    for name in ['a', 'b']:
        p = ET.SubElement(mlt, 'producer', id=name, **{'in': '0', 'out': str(frames-1)})
        ET.SubElement(p, 'property', name='mlt_service').text = 'avformat'
        ET.SubElement(p, 'property', name='threads').text = '1'
        ET.SubElement(p, 'property', name='resource').text = str(WORK / f'{name}.mkv')
    tractor = ET.SubElement(mlt, 'tractor', id='tractor', **{'in': '0', 'out': str(frames-1)})
    for name in ['a', 'b']:
        ET.SubElement(tractor, 'track', producer=name)
    for kind in ['mix', service]:
        t = ET.SubElement(tractor, 'transition', **{'in': '0', 'out': str(frames-1)})
        props = {'a_track': '0', 'b_track': '1', 'mlt_service': kind}
        props.update({'start': '-1', 'sum': '1'} if kind == 'mix' else {'switch_point': str(point), 'zoom': str(zoom), 'motion_blur': str(blur)})
        for key, value in props.items():
            ET.SubElement(t, 'property', name=key).text = value
    path = WORK / f'{tag}.mlt'
    ET.ElementTree(mlt).write(path)
    output = WORK / f'{tag}.mkv'
    with (WORK / f'{tag}-melt.log').open('wb') as log:
        subprocess.run([str(MELT), str(path), '-consumer', f'avformat:{output}',
                        'vcodec=ffv1', 'acodec=pcm_s16le', 'real_time=-1', 'threads=1'] + (['pix_fmt=bgra'] if rgb else []),
                       env=env, stdin=subprocess.DEVNULL, stdout=log,
                       stderr=subprocess.STDOUT, check=True, timeout=45)
    rgb = run([FFMPEG, '-v', 'error', '-i', output, '-map', '0:v:0', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-'])
    audio = run([FFMPEG, '-v', 'error', '-i', output, '-map', '0:a:0', '-f', 's16le', '-'])
    if len(rgb) != frames * 160 * 90 * 3:
        raise RuntimeError(f'Wrong frame count: {tag}: {len(rgb)}')
    return rgb, audio

baseline, baseline_audio = render('luma', 0.5)
results = []
for frames in [1, 2, 3, 24, 25]:
    for point in [0.0, 0.2, 0.5, 0.8, 1.0]:
        rgb, audio = render('speedzoom_transition', point, frames)
        k = 0 if frames == 1 else 1 if frames == 2 else max(1, min(frames-2, math.floor(point*(frames-1)+0.5)))
        for n in range(frames):
            offset = (n * 160 * 90 + 45 * 160 + 80) * 3
            red, green, blue = rgb[offset:offset+3]
            correct = blue > 200 and red < 30 if n >= k else red > 200 and blue < 30
            if not correct:
                raise RuntimeError(f'{frames=} {point=} {n=} {k=}: unexpected pixel {(red,green,blue)}')
        if frames == 25 and audio != baseline_audio:
            raise RuntimeError('Video transition changed independent mix audio')
        if frames > 2 and not any(audio):
            raise RuntimeError('Rendered audio is silent')
        results.append({'frames': frames, 'switch_point': point, 'first_b': k})
print(f'PASS: {len(results)} real FFV1/PCM renders; frame-exact A/B; audio equals luma/mix baseline')
(WORK / 'results.json').write_text(json.dumps(results, indent=2)+'\n')

if not BUNDLE:
    run([BUILD/'extensions/extension_graph', BUILD/'extensions/repository', WORK], env=env)
    outputs = []
    for kind in ['luma','speed']:
        output = WORK/f'graph-{kind}.mkv'
        run([MELT, WORK/f'graph-{kind}.mlt', '-consumer', f'avformat:{output}',
             'vcodec=ffv1','acodec=pcm_s16le','real_time=-1','threads=1'],env=env,timeout=45)
        audio = run([FFMPEG,'-v','error','-i',output,'-map','0:a:0','-f','s16le','-'])
        outputs.append(audio)
    if outputs[0] != outputs[1] or not any(outputs[1]):
        raise RuntimeError('Replacing the video service changed mix audio')
    print('PASS: real playlist mix, XML clone, service replacement and export preserve audio byte-for-byte')

# Patterned export oracle: a smooth RGB ramp reveals the centered crop/scale.
# Both inputs use the same pattern; the earlier colored cases prove clip selection.
ppm = WORK / 'ramp.ppm'
ppm.write_bytes(b'P6\n160 90\n255\n' + bytes(
    value for y in range(90) for x in range(160)
    for value in (x, y*2, (x+y)//2)))
for name, frequency in [('a',440),('b',880)]:
    run([FFMPEG, '-v','error','-y','-loop','1','-i',ppm,'-f','lavfi','-i',
         f'sine=frequency={frequency}:sample_rate=48000:duration=2',
         '-t','2','-r','25','-c:v','ffv1','-pix_fmt','yuv444p','-c:a','pcm_s16le', WORK/f'{name}.mkv'])
for fps in [25,30,50,60]:
    reference, _ = render('speedzoom_transition',0.5,13,1,fps)
    for point, zoom in [(0.25,3),(0.5,12),(0.75,4.5)]:
        rgb, _ = render('speedzoom_transition',point,13,zoom,fps)
        peak = math.floor(point*12+0.5)
        for n in range(13):
            t = n/peak if n <= peak else (12-n)/(12-peak)
            scale = 1+(zoom-1)*t*t
            for y in range(4,86,9):
                for x in range(4,156,11):
                    sx = (x-79.5)/scale+79.5
                    sy = (y-44.5)/scale+44.5
                    x0,y0 = int(sx),int(sy)
                    fx,fy = sx-x0,sy-y0
                    for c in range(3):
                        expected = sum(reference[(yy*160+xx)*3+c]*weight
                            for xx,yy,weight in [(x0,y0,(1-fx)*(1-fy)),
                            (x0+1,y0,fx*(1-fy)),(x0,y0+1,(1-fx)*fy),(x0+1,y0+1,fx*fy)])
                        actual = rgb[(n*160*90+y*160+x)*3+c]
                        if abs(actual-expected)>6:
                            raise RuntimeError(f'Zoom export mismatch: {fps=} {point=} {zoom=} {n=} {actual=} {expected=}')
print('PASS: patterned zoom export oracle at 25/30/50/60 FPS, asymmetric peaks and zoom 1/3/4.5/12')

# P2 export oracle, sharing the P1 identity reference but independently integrating
# radial shutter positions in source coordinates. Audio must remain byte-identical.
blur_results = []
for fps in [25,30,50,60]:
    identity, _ = render('speedzoom_transition',0.5,13,1,fps,0,rgb=True)
    for point, zoom, strength in [(0.25,1,1),(0.25,3,0.6),(0.5,6,1),(0.75,12,1)]:
        sharp, sharp_audio = render('speedzoom_transition',point,13,zoom,fps,0,rgb=True)
        blurred, blurred_audio = render('speedzoom_transition',point,13,zoom,fps,strength,rgb=True)
        assert sharp_audio == blurred_audio, 'Blur changed mix audio'
        peak = math.floor(point*12+0.5)
        changed = 0
        for n in range(13):
            t = n/peak if n<=peak else (12-n)/(12-peak)
            scale = 1+(zoom-1)*t*t
            half=strength*min(0.45*fps,0.25*(n if n<peak else 12-n))
            phase_start,phase_end=(0,peak) if n<peak else (peak,12)
            start=max(phase_start,min(n-half,phase_end-2*half)); end=start+2*half
            def sample_scale(time):
                progress=time/peak if time<=peak else (12-time)/(12-peak)
                return 1+(zoom-1)*progress*progress
            samples=max(4,min(24,math.ceil(4+24*abs(math.log(sample_scale(end)/sample_scale(start))))))
            amount = half if n not in [0,12] else 0
            frame = slice(n*160*90*3,(n+1)*160*90*3)
            if amount==0 or zoom==1:
                assert sharp[frame] == blurred[frame], f'Blur outside window: {fps=} {n=}'
                continue
            changed += sharp[frame] != blurred[frame]
            for y in range(5,85,13):
                for x in range(5,155,17):
                    for c in range(3):
                        expected = 0
                        for sample in range(samples):
                            time=n if sample==0 else start+(end-start)*(sample-1)/(samples-2)
                            shutter_weight=0.55 if sample==0 else 0.45/(samples-1)
                            reciprocal = 1/sample_scale(time)
                            sx=(x-79.5)*reciprocal+79.5; sy=(y-44.5)*reciprocal+44.5
                            x0,y0=int(sx),int(sy);fx,fy=sx-x0,sy-y0
                            expected += sum(identity[(yy*160+xx)*3+c]*weight
                                for xx,yy,weight in [(x0,y0,(1-fx)*(1-fy)),(x0+1,y0,fx*(1-fy)),
                                (x0,y0+1,(1-fx)*fy),(x0+1,y0+1,fx*fy)])*shutter_weight
                        assert abs(blurred[(n*160*90+y*160+x)*3+c]-expected)<=6, f'Radial export mismatch {fps=} {point=} {zoom=} {strength=} {n=} {x=} {y=} {c=} actual={blurred[(n*160*90+y*160+x)*3+c]} {expected=}'
        if zoom>1: assert changed>0, 'Blur has no visible pixel effect'
        blur_results.append(dict(fps=fps,zoom=zoom,switch_point=point,motion_blur=strength))
(WORK/'blur-results.json').write_text(json.dumps(blur_results,indent=2)+'\n')
print('PASS: radial blur exports, curve-bounded exposure/direction, exact sharp endpoints, unchanged audio at 25/30/50/60 FPS')
