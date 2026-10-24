#!/usr/bin/python3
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
                          stderr=subprocess.PIPE, **kwargs).stdout

for name, color, frequency in [('a', 'red', 440), ('b', 'blue', 880)]:
    run([FFMPEG, '-v', 'error', '-y', '-f', 'lavfi', '-i',
         f'color=c={color}:s=160x90:r=25:d=2', '-f', 'lavfi', '-i',
         f'sine=frequency={frequency}:sample_rate=48000:duration=2',
         '-c:v', 'ffv1', '-c:a', 'pcm_s16le', WORK / f'{name}.mkv'])

def render(service, point, frames=25):
    tag = f'{service}-{point}-{frames}'
    mlt = ET.Element('mlt', producer='tractor')
    ET.SubElement(mlt, 'profile', frame_rate_num='25', frame_rate_den='1',
                  width='160', height='90', progressive='1', sample_aspect_num='1',
                  sample_aspect_den='1', display_aspect_num='16', display_aspect_den='9', colorspace='709')
    for name in ['a', 'b']:
        p = ET.SubElement(mlt, 'producer', id=name, **{'in': '0', 'out': str(frames-1)})
        ET.SubElement(p, 'property', name='mlt_service').text = 'avformat'
        ET.SubElement(p, 'property', name='resource').text = str(WORK / f'{name}.mkv')
    tractor = ET.SubElement(mlt, 'tractor', id='tractor', **{'in': '0', 'out': str(frames-1)})
    for name in ['a', 'b']:
        ET.SubElement(tractor, 'track', producer=name)
    for kind in ['mix', service]:
        t = ET.SubElement(tractor, 'transition', **{'in': '0', 'out': str(frames-1)})
        props = {'a_track': '0', 'b_track': '1', 'mlt_service': kind}
        props.update({'start': '-1', 'sum': '1'} if kind == 'mix' else {'switch_point': str(point)})
        for key, value in props.items():
            ET.SubElement(t, 'property', name=key).text = value
    path = WORK / f'{tag}.mlt'
    ET.ElementTree(mlt).write(path)
    output = WORK / f'{tag}.mkv'
    try:
        run([MELT, path, '-consumer', f'avformat:{output}',
             'vcodec=ffv1', 'acodec=pcm_s16le', 'real_time=-1', 'threads=1'], env=env, timeout=45)
    except subprocess.CalledProcessError as exc:
        raise RuntimeError(exc.stderr.decode(errors='replace')) from exc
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
