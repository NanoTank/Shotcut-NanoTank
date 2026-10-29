#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Phase-3 Qt menu, RIFE, editable ramp and timeline undo/redo test."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import shutil
import sys
from workspace import Workspace

root=Path(__file__).resolve().parents[2]
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--source',type=Path,required=True,help='Source video (read only)')
p.add_argument('--source-in', type=int, default=125, help='In point in 25fps project frames')
p.add_argument('--source-frames', type=int, default=100)
p.add_argument('--bundle',type=Path,default=root/'build/rife-phase3-review/bundle')
p.add_argument('--cache-from',type=Path,help='Seed immutable cache results via private hardlinks; never modify the original')
p.add_argument('--gui-only',action='store_true',help='Run the Qt/worker/timeline checks without repeating MLT export audits')
p.add_argument('--keep-for-review',action='store_true',help='Hold this test run until explicit manual approval')
p.add_argument('--baseline-core',type=Path,help='Compare patched export to this unmodified core module')
a=p.parse_args()
workspace=Workspace('rife','gui',manual=a.keep_for_review)
work=workspace.path
appdata=work/'appdata';appdata.mkdir()
if a.cache_from:
    (work/'results').mkdir()
    for media in ([a.cache_from] if a.cache_from.is_file() else a.cache_from.glob('*.mov')):
        manifest=media.with_suffix('.json')
        if manifest.is_file():
            os.link(media,work/'results'/media.name)
            shutil.copyfile(manifest,work/'results'/manifest.name)

(appdata/'shotcut.ini').write_text('[player]\nprofile=atsc_1080p_25\noldVideoOutput=true\n')
env=dict(os.environ,QT_QPA_PLATFORM='offscreen',QT_QUICK_BACKEND='software',
         SDL_AUDIODRIVER='dummy',RIFE_SELFTEST='1',RIFE_SELFTEST_SOURCE=str(a.source.resolve()),
         RIFE_SELFTEST_WORK=str(work),RIFE_SELFTEST_IN=str(a.source_in),
         RIFE_SELFTEST_FRAMES=str(a.source_frames),XDG_CONFIG_HOME=str(work/'config'),
         XDG_DATA_HOME=str(work/'data'),XDG_CACHE_HOME=str(work/'cache'))
for name in ('SPEEDZOOM_SELFTEST','LD_LIBRARY_PATH','QT_PLUGIN_PATH','QML2_IMPORT_PATH'):
    env.pop(name,None)
with (work/'application.log').open('wb') as log:
    result=workspace.run([str(a.bundle.resolve()/'shotcut'),'--appdata',str(appdata)],
                          env=env,stdin=subprocess.DEVNULL,stdout=log,stderr=subprocess.STDOUT,timeout=900)
marker=work/'gui-passed.json'
if result.returncode or not marker.is_file():
    raise SystemExit(f'GUI test failed ({result.returncode}); logs retained: {work}')
report=json.loads(marker.read_text())
report['interpolation']=json.loads(Path(report['result']).with_suffix('.json').read_text())['report']
report['mlt_exports_checked']=not a.gui_only
if not a.gui_only:
    # Export the actual chain serialized after the GUI timeline replacement.
    # No independent fixture curve is substituted for the application result.
    sys.path.insert(0,str(root/'extensions/prototypes/rife'))
    from ffv1 import progressive_ffv1
    bundle=a.bundle.resolve()
    render_env=dict(os.environ,LD_LIBRARY_PATH=str(bundle/'lib'),
                    MLT_REPOSITORY=str(bundle/'lib/mlt-7'),MLT_DATA=str(bundle/'share/mlt-7'),
                    MLT_PROFILES_PATH=str(bundle/'share/mlt-7/profiles'),
                    QT_QPA_PLATFORM='offscreen',QT_PLUGIN_PATH=str(bundle/'lib/qt6'),
                    XDG_CONFIG_HOME=str(work/'config'),XDG_DATA_HOME=str(work/'data'),
                    XDG_CACHE_HOME=str(work/'cache'))
    from rife_ramp_oracle import audio_timing
    audio_hashes=[]
    export_reports=[]
    for pitch in (0,1):
        xml=work/f'ramp-pitch{pitch}.mlt'
        raw=work/f'ramp-pitch{pitch}-raw.mkv'
        output=work/f'ramp-pitch{pitch}.mkv'
        with (work/f'export-pitch{pitch}.log').open('wb') as log:
            workspace.run([str(bundle/'bin/melt'),'-profile','atsc_1080p_25',str(xml),'-consumer',f'avformat:{raw}',
                           'vcodec=ffv1','acodec=pcm_s24le','pix_fmt=yuv422p',
                           'progressive=1','top_field_first=0','real_time=-1','threads=1','f=matroska'],
                          env=render_env,stdin=subprocess.DEVNULL,stdout=log,stderr=subprocess.STDOUT,
                          timeout=600,check=True)
        info=progressive_ffv1(raw,output)
        vf=[f for f in info['frames'] if f['media_type']=='video']
        af=[f for f in info['frames'] if f['media_type']=='audio']
        assert next(s for s in info['streams'] if s['codec_type']=='video')['r_frame_rate']=='25/1'
        assert len(vf)==report['output_frames'] and all(abs(float(f['best_effort_timestamp_time'])-i/25)<0.0011 for i,f in enumerate(vf))
        samples=sum(f['nb_samples'] for f in af)
        assert samples==report['output_frames']*1920, samples # 25.72 s * 48000 Hz
        digest=workspace.run(['ffmpeg','-v','error','-i',str(output),'-map','0:a:0','-f','hash','-hash','sha256','-'],
                             capture_output=True,check=True).stdout.decode().strip()
        audio_hashes.append(digest)
        export_reports.append(dict(pitch=pitch,frames=len(vf),seconds=report['output_seconds'],audio_samples=samples,
                                   field_order=next(s for s in info['streams'] if s['codec_type']=='video').get('field_order'),
                                   audio_timing=audio_timing(info,report['output_seconds'])))
        raw.unlink() # Verified lossless normalized delivery is sufficient for manual review.
    assert audio_hashes[0]!=audio_hashes[1], 'pitch variants should differ'
    from rife_ramp_oracle import check
    from fractions import Fraction
    interpolation=report['interpolation']
    report['frame_oracle']=check(work,bundle,workspace,render_env,
                                Fraction(a.source_frames,25),
                                Fraction(interpolation['output_fps']),interpolation['output_frames'])
    report['exports']=export_reports
    report['audio_modes_differ']=True
    if a.baseline_core:
        # Only the core module differs. Same actual saved GUI chain, source,
        # decoder, audio, project profile and encode settings as the patched run.
        repository=work/'baseline-repository';repository.mkdir()
        for module in (bundle/'lib/mlt-7').glob('*.so'):
            (repository/module.name).symlink_to(module)
        (repository/'libmltcore.so').unlink()
        (repository/'libmltcore.so').symlink_to(a.baseline_core.resolve())
        baseline_env=dict(render_env,MLT_REPOSITORY=str(repository))
        baseline=work/'baseline.mkv'
        with (work/'baseline-export.log').open('wb') as log:
            workspace.run([str(bundle/'bin/melt'),'-profile','atsc_1080p_25',
                           str(work/'ramp-pitch0.mlt'),'-consumer',f'avformat:{baseline}',
                           'vcodec=ffv1','acodec=pcm_s24le','pix_fmt=yuv422p',
                           'progressive=1','top_field_first=0','real_time=-1','threads=1','f=matroska'],
                          env=baseline_env,stdout=log,stderr=log,check=True,timeout=600)
        audio=workspace.run(['ffmpeg','-v','error','-i',str(baseline),'-map','0:a:0',
                             '-f','hash','-hash','sha256','-'],capture_output=True,check=True).stdout.decode().strip()
        assert audio==audio_hashes[0], 'timing correction must preserve baseline decoded audio'
        def hashes(path):
            data=workspace.run(['ffmpeg','-v','error','-i',str(path),'-map','0:v:0',
                                '-pix_fmt','yuv422p','-f','framehash','-hash','sha256','-'],
                               capture_output=True,check=True).stdout.decode()
            return [line.split(',')[-1].strip() for line in data.splitlines() if not line.startswith('#')]
        before=hashes(baseline);after=hashes(work/'ramp-pitch0.mkv')
        assert len(before)==len(after)==report['output_frames']
        assert before[134]==before[135] and after[134]!=after[135], 'known duplicate must be fixed'
        changed=[p for p in range(len(before)) if before[p]!=after[p]]
        report['baseline_comparison']=dict(audio_identical=True,changed_frames=changed,
                                           duplicate_134_135_fixed=True,
                                           first_frame_identical=before[0]==after[0],
                                           last_frame_identical=before[-1]==after[-1])
    (work/'gui-passed.json').write_text(json.dumps(report,indent=2)+'\n')
(work/'gui-passed.json').write_text(json.dumps(report,indent=2)+'\n')
workspace.success()
print(json.dumps(dict(work=str(work),reports=str(workspace.report_path),retained=a.keep_for_review,**report),indent=2))
