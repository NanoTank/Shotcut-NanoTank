#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Real RIFE factor/cache/integrity checks on an explicitly synthetic small fixture."""
import argparse
import json
from pathlib import Path
import subprocess
import sys
from workspace import Workspace

root=Path(__file__).resolve().parents[2]
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--rife-bin',type=Path,default=Path.home()/'Rife/rife/rife-ncnn-vulkan')
p.add_argument('--model',type=Path,default=Path.home()/'Rife/rife/rife-v2.3')
a=p.parse_args()
workspace=Workspace('rife','worker')
work=workspace.path
source=work/'source.mov'
workspace.run(['ffmpeg','-v','error','-n','-f','lavfi','-i','testsrc2=size=64x36:rate=25:duration=1',
                '-f','lavfi','-i','sine=frequency=700:sample_rate=48000:duration=1',
                '-c:v','prores_ks','-profile:v','3','-pix_fmt','yuv422p10le','-c:a','pcm_s16le',str(source)],check=True)
results={}
for factor in (2,4,16):
    cmd=[sys.executable,str(root/'extensions/prototypes/rife/gui_worker.py'),'--input',str(source),
         '--start','0.04','--duration','0.08','--factor',str(factor),'--directory',str(work/'results'),
         '--rife-bin',str(a.rife_bin),'--model',str(a.model)]
    def invoke(tag,ok=True):
        run=workspace.run(cmd,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=300)
        (work/f'{factor}-{tag}.log').write_bytes(run.stdout)
        events=[json.loads(line) for line in run.stdout.decode().splitlines()]
        assert (run.returncode==0)==ok,events
        return events[-1]
    first=invoke('first');again=invoke('again')
    assert first['event']=='result' and not first['reused'] and again['reused']
    r=first['report']; assert r['output_frames']==2*factor and r['output_fps']==str(25*factor)
    assert r['audio_packet_payloads_equal'] and r['video_duration']=='0.080000'
    results[str(factor)]=r
    if factor==2:
        path=Path(first['path']); old=path.read_bytes()+b'intentional-test-corruption'
        path.write_bytes(old)
        rejected=invoke('corrupt',False)
        assert rejected['event']=='error' and path.read_bytes()==old
assert not list((work/'results').glob('.nanotank-rife-*'))
(work/'passed.json').write_text(json.dumps(results,indent=2)+'\n')
workspace.success()
print(f'PASS: actual factors 2/4/16, audio, cache reuse, corruption rejection; temporary files cleaned; reports: {workspace.report_path}')
