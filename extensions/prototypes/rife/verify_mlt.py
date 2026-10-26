#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Export oracle for the four-second 200fps/1kHz diagnostic fixture. Requires numpy."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import xml.etree.ElementTree as ET

import numpy as np
from interpolate import probe, run
from ffv1 import progressive_ffv1


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--input', type=Path, required=True)
    p.add_argument('--bundle', type=Path, required=True, help='Extracted usr/bin directory')
    p.add_argument('--work-dir', type=Path, required=True, help='New directory')
    a = p.parse_args()
    source, bundle, work = a.input.resolve(), a.bundle.resolve(), a.work_dir.resolve()
    work.mkdir(parents=True, exist_ok=False)
    env = dict(os.environ, LD_LIBRARY_PATH=str(bundle/'lib'),
               MLT_REPOSITORY=str(bundle/'lib/mlt-7'), MLT_DATA=str(bundle/'share/mlt-7'),
               MLT_PROFILES_PATH=str(bundle/'share/mlt-7/profiles'), QT_QPA_PLATFORM='offscreen',
               QT_PLUGIN_PATH=str(bundle/'lib/qt6'), LADSPA_PATH=str(bundle/'lib/ladspa'),
               XDG_CONFIG_HOME=str(work/'config'), XDG_DATA_HOME=str(work/'data'),
               XDG_CACHE_HOME=str(work/'cache'))
    exports = {}
    cases = [('native', 200, 800, None, 0),
             ('slow-pitch0', 25, 800, '0=0.125;799=0.125', 0),
             ('slow-pitch1', 25, 800, '0=0.125;799=0.125', 1),
             ('ramp-pitch0', 25, 100, '0=1;25=0.125;74=0.125;99=1', 0),
             ('ramp-pitch1', 25, 100, '0=1;25=0.125;74=0.125;99=1', 1)]
    for name, fps, count, mapping, pitch in cases:
        root = ET.Element('mlt', producer='timeline')
        ET.SubElement(root, 'profile', frame_rate_num=str(fps), frame_rate_den='1',
                      width='320', height='180', progressive='1', sample_aspect_num='1',
                      sample_aspect_den='1', display_aspect_num='16', display_aspect_den='9',
                      colorspace='709', description='NanoTank RIFE diagnostic')
        chain = ET.SubElement(root, 'chain', id='clip', **{'out': str(count-1)})
        properties = dict(length=str(count), resource=str(source), mlt_service='avformat', eof='pause')
        for key, value in properties.items():
            ET.SubElement(chain, 'property', name=key).text = value
        if mapping:
            link = ET.SubElement(chain, 'link', **{'in': '0', 'out': str(count-1)})
            for key, value in {'mlt_service': 'timeremap', 'shotcut:filter': 'speedForward',
                               'speed_map': mapping, 'image_mode': 'nearest', 'pitch': str(pitch)}.items():
                ET.SubElement(link, 'property', name=key).text = value
        playlist = ET.SubElement(root, 'playlist', id='timeline')
        ET.SubElement(playlist, 'entry', producer='clip', **{'in': '0', 'out': str(count-1)})
        xml = work/f'{name}.mlt'
        ET.ElementTree(root).write(xml)
        output = work/f'{name}.mkv'
        raw_output = work/f'{name}.mlt-raw.mkv'
        print(f'Export {name}', flush=True)
        with (work/f'{name}.log').open('wb') as log:
            subprocess.run([str(bundle/'bin/melt'), str(xml), '-consumer', f'avformat:{raw_output}',
                            'vcodec=ffv1', 'acodec=pcm_s16le', 'pix_fmt=yuv422p',
                            'progressive=1', 'top_field_first=0',
                            'real_time=-1', 'threads=1', 'f=matroska'], env=env,
                           stdin=subprocess.DEVNULL, stdout=log, stderr=subprocess.STDOUT,
                           timeout=180, check=True)
        progressive_ffv1(raw_output, output)
        raw = run(['ffmpeg', '-v', 'error', '-i', output, '-map', '0:v:0',
                   '-pix_fmt', 'yuv422p', '-f', 'rawvideo', '-'])
        size = 320*180*2
        hashes = [hashlib.sha256(raw[i:i+size]).hexdigest() for i in range(0,len(raw),size)]
        pcm = np.frombuffer(run(['ffmpeg', '-v', 'error', '-i', output, '-map', '0:a:0',
                                '-ac', '1', '-ar', '48000', '-f', 'f32le', '-']), dtype='<f4')
        frequencies = []
        for start in ([2, 10, 20, 29] if name.startswith('slow') else [0.5, 1.5, 2.5, 3]):
            segment = pcm[int(start*48000):int((start+0.5)*48000)]
            if len(segment) != 24000:
                continue
            spectrum = np.abs(np.fft.rfft(segment*np.hanning(len(segment))))
            frequencies.append(float(np.argmax(spectrum)*48000/len(segment)))
        info = probe(output, count_frames=True)
        exports[name] = dict(frames=len(hashes), hashes=hashes, audio_samples=len(pcm),
                             audio_rms=float(np.sqrt(np.mean(pcm**2))),
                             dominant_hz=frequencies,
                             streams=[{k:s.get(k) for k in ('codec_type','avg_frame_rate','duration','nb_read_frames')}
                                      for s in info['streams']])
        if len(hashes) != count or len(pcm) != round(count/fps*48000):
            raise RuntimeError(f'{name}: frame/sample count mismatch')
        if not np.isfinite(pcm).all() or exports[name]['audio_rms'] < 0.01:
            raise RuntimeError(f'{name}: invalid or silent diagnostic audio')
    native = exports['native']['hashes']
    for name in ['slow-pitch0', 'slow-pitch1']:
        # Floating integration can fall just below an integer source frame boundary.
        matches = [min([abs(j-i) for j in range(max(0,i-1), min(800,i+2)) if native[j] == h], default=999)
                   for i,h in enumerate(exports[name]['hashes'])]
        exports[name]['max_source_index_error'] = max(matches)
        exports[name]['exact_index_matches'] = sum(h == native[i] for i,h in enumerate(exports[name]['hashes']))
        exports[name]['unique_video_frames'] = len(set(exports[name]['hashes']))
        exports[name]['adjacent_equal_frames'] = sum(x == y for x,y in zip(
            exports[name]['hashes'], exports[name]['hashes'][1:]))
        if max(matches) > 1:
            raise RuntimeError(f'{name}: does not use the high fps source frames')
        expected = 125 if name.endswith('0') else 1000
        if any(abs(f-expected) > 5 for f in exports[name]['dominant_hz']):
            raise RuntimeError(f'{name}: unexpected audio pitch')
    times = [0.0]
    for i in range(99):
        speed = 1 - 0.875*i/25 if i <= 25 else (0.125 if i <= 74 else 0.125+0.875*(i-74)/25)
        times.append(times[-1]+speed/25)
    for name in ['ramp-pitch0', 'ramp-pitch1']:
        errors = []
        indices = []
        for t,h in zip(times, exports[name]['hashes']):
            expected = int(t*200)
            options = [j for j in range(max(0,expected-1), min(800,expected+2)) if native[j] == h]
            indices.append(min(options, key=lambda j:abs(j-expected)) if options else -999)
            errors.append(min([abs(j-expected) for j in options], default=999))
        exports[name]['source_indices'] = indices
        exports[name]['max_source_index_error'] = max(errors)
        if max(errors) > 1:
            raise RuntimeError(f'{name}: ramp does not match source frame oracle')
        hz = exports[name]['dominant_hz']
        if name.endswith('1') and any(abs(f-1000) > 20 for f in hz):
            raise RuntimeError(f'{name}: pitch compensation outside diagnostic tolerance')
        if name.endswith('0') and any(abs(f-125) > 5 for f in hz[1:3]):
            raise RuntimeError(f'{name}: slow plateau audio pitch mismatch')
    exports['native']['unique_video_frames'] = len(set(native))
    for item in exports.values():
        item.pop('hashes')
    (work/'results.json').write_text(json.dumps(exports, indent=2)+'\n')
    print(json.dumps(exports, indent=2))


if __name__ == '__main__':
    main()
