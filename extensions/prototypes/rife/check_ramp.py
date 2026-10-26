#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Compare sampled ramp frames with independent native-200fps MLT seeks."""
import argparse
import json
import math
import os
from pathlib import Path
import subprocess
import xml.etree.ElementTree as ET

from interpolate import run
from ffv1 import progressive_ffv1


def check_ramp(work, bundle):
    project = ET.parse(work/'ramp-pitch0.mlt').getroot()
    link = project.find('chain/link')
    mapping = link.find("property[@name='speed_map']").text
    keys = [(int(k), float(v)) for k,v in (item.split('=') for item in mapping.split(';'))]
    count = int(project.find('playlist/entry').get('out'))+1
    def speed(position):
        for (lo,a),(hi,b) in zip(keys,keys[1:]):
            if lo <= position <= hi:
                return a+(b-a)*(position-lo)/(hi-lo)
        return keys[-1][1]
    times = [0.0]
    for i in range(count-1):
        times.append(times[-1]+speed(i)/25)
    positions = sorted(p for p in {0, 25, 50, 56, 62, 75, 88, 99, count-1} if p < count)
    expected = [math.floor(times[p]*200) for p in positions]
    root = ET.Element('mlt', producer='samples')
    attrs = dict(project.find('profile').attrib, frame_rate_num='200')
    ET.SubElement(root, 'profile', **attrs)
    chain = ET.SubElement(root, 'chain', id='native', **{'in':'0','out':'799'})
    for key,value in {'length':'800','mlt_service':'avformat',
                      'resource':str(work/'interpolated-200fps.mov')}.items():
        ET.SubElement(chain,'property',name=key).text=value
    playlist = ET.SubElement(root,'playlist',id='samples')
    candidates = []
    for n in expected:
        group = [max(0,n-1), n, min(799,n+1)]
        candidates.append(group)
        for frame in group:
            ET.SubElement(playlist,'entry',producer='native',**{'in':str(frame),'out':str(frame)})
    xml, output = work/'native-samples.mlt', work/'native-samples.mkv'
    raw = work/'native-samples.mlt-raw.mkv'
    if output.exists():
        raise RuntimeError('Native samples already exist; do not overwrite')
    ET.ElementTree(root).write(xml)
    env = dict(os.environ, LD_LIBRARY_PATH=str(bundle/'lib'),
               MLT_REPOSITORY=str(bundle/'lib/mlt-7'), MLT_DATA=str(bundle/'share/mlt-7'),
               MLT_PROFILES_PATH=str(bundle/'share/mlt-7/profiles'), QT_QPA_PLATFORM='offscreen',
               QT_PLUGIN_PATH=str(bundle/'lib/qt6'), LADSPA_PATH=str(bundle/'lib/ladspa'),
               XDG_CONFIG_HOME=str(work/'appdata/config'), XDG_DATA_HOME=str(work/'appdata/data'),
               XDG_CACHE_HOME=str(work/'appdata/cache'))
    with (work/'native-samples.log').open('wb') as log:
        subprocess.run([str(bundle/'bin/melt'),str(xml),'-consumer',f'avformat:{raw}',
                        'vcodec=ffv1','pix_fmt=yuv422p','an=1','progressive=1',
                        'top_field_first=0','real_time=-1','threads=1'],
                       env=env,stdin=subprocess.DEVNULL,stdout=log,stderr=subprocess.STDOUT,
                       timeout=600,check=True)
    progressive_ffv1(raw, output)
    def framehash(path):
        data = run(['ffmpeg','-v','error','-i',path,'-map','0:v:0','-pix_fmt','yuv422p',
                    '-f','framehash','-hash','sha256','-']).decode()
        return [line.split(',')[-1].strip() for line in data.splitlines() if not line.startswith('#')]
    native, ramp = framehash(output), framehash(work/'ramp-pitch0.mkv')
    if len(native) != 3*len(positions) or len(ramp) != count:
        raise RuntimeError('Frame oracle export count mismatch')
    checks = []
    for i,(p,n) in enumerate(zip(positions,expected)):
        matches = [j for j,h in zip(candidates[i],native[3*i:3*i+3]) if h==ramp[p]]
        if not matches:
            raise RuntimeError(f'Ramp frame {p} does not match a native 200fps frame near {n}')
        chosen = min(matches,key=lambda j:abs(j-n))
        checks.append({'output_frame':p,'expected_native_frame':n,'matched_native_frame':chosen,
                       'index_error':abs(chosen-n),'is_intermediate':chosen % 8 != 0})
    result = {'checks':checks,'all_match_within_one_200fps_frame':True,
              'additional_frames_observed':any(c['is_intermediate'] for c in checks),
              'last_source_time':times[-1], 'source_interval_end':times[-1]+speed(count-1)/25,
              'covers_four_source_seconds':times[-1]<4 <= times[-1]+speed(count-1)/25+1e-9}
    (work/'frame-oracle.json').write_text(json.dumps(result,indent=2)+'\n')
    if not result['additional_frames_observed']:
        raise RuntimeError('Samples did not demonstrate any additional frames')
    return result


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--work-dir',type=Path,required=True)
    p.add_argument('--bundle',type=Path,required=True)
    a=p.parse_args()
    print(json.dumps(check_ramp(a.work_dir.resolve(),a.bundle.resolve()),indent=2))
