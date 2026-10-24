#!/usr/bin/python3
"""Run the real Qt properties/undo test, then render the saved full Shotcut timeline."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import tempfile
root=Path(__file__).resolve().parents[2]
parser=argparse.ArgumentParser()
parser.add_argument('--appdir',type=Path)
args=parser.parse_args()
(root/'appdata').mkdir(exist_ok=True)
# Kept for diagnosis and manual inspection; never touch a user's existing project.
work=Path(tempfile.mkdtemp(prefix='application-test-',dir=root/'appdata'))
project=work/'project.mlt'
env=dict(os.environ,QT_QPA_PLATFORM='offscreen',SHOTCUT_NANOTANK_APPDATA=str(work),
         SPEEDZOOM_SELFTEST='1',SPEEDZOOM_SELFTEST_OUTPUT=str(project))
if args.appdir:
    appdir=args.appdir.resolve()
    env['APPDIR']=str(appdir)
    command=[str(appdir/'AppRun')]
    bundle=appdir/'usr/bin'
else:
    command=[str(root/'extensions/build/run-local.sh')]
    bundle=None
with (work/'application.log').open('wb') as log:
    subprocess.run(command,cwd=root,env=env,stdout=log,stderr=subprocess.STDOUT,timeout=50,check=True)
# Upstream's watchdog can hide a child failure. Require a fresh explicit success marker.
if not project.with_suffix('.mlt.passed').exists():
    raise RuntimeError(f'Application selftest did not pass; inspect {work}')
renderenv=dict(os.environ,MLT_REPOSITORY=str(bundle/'lib/mlt-7') if bundle else str(root/'build/local/extensions/repository'),
               MLT_DATA=str(bundle/'share/mlt-7') if bundle else '/usr/share/mlt-7',
               MLT_PROFILES_PATH=str(bundle/'share/mlt-7/profiles') if bundle else '/usr/share/mlt-7/profiles',
               QT_QPA_PLATFORM='offscreen',XDG_CONFIG_HOME=str(work/'config'),XDG_DATA_HOME=str(work/'data'))
for name in ['LD_LIBRARY_PATH','QT_PLUGIN_PATH','QML2_IMPORT_PATH']:
    renderenv.pop(name,None)
if bundle:
    renderenv['LD_LIBRARY_PATH']=str(bundle/'lib')
    renderenv['QT_PLUGIN_PATH']=str(bundle/'lib/qt6')
    renderenv['QML2_IMPORT_PATH']=str(bundle/'lib/qml')
melt=bundle/'bin/melt' if bundle else Path('/usr/bin/melt')
output=work/'export.mkv'
with (work/'render.log').open('wb') as log:
    subprocess.run([str(melt),str(project),'-consumer',f'avformat:{output}',
                    'vcodec=ffv1','acodec=pcm_s16le','real_time=-1','threads=1'],
                   env=renderenv,stdout=log,stderr=subprocess.STDOUT,timeout=60,check=True)
ffmpeg=str(bundle/'ffmpeg') if bundle else 'ffmpeg'
rgb=subprocess.check_output([ffmpeg,'-v','error','-i',str(output),'-map','0:v:0',
                             '-vf','scale=1:1','-pix_fmt','rgb24','-f','rawvideo','-'])
if len(rgb)!=75*3:raise RuntimeError(f'Unexpected exported timeline length: {len(rgb)//3}')
for n in range(75):
    red,green,blue=rgb[n*3:n*3+3]
    good=(red>200 and blue<30) if n<30 else (blue>200 and red<30)
    if not good:raise RuntimeError(f'Wrong exported frame {n}: {(red,green,blue)}')
print('PASS: real Shotcut properties, both trim-removal directions, undo/redo, save/reopen, preview start/stop and full timeline export')
print('Artifacts:',work)
