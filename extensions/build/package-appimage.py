#!/usr/bin/python3
"""Assemble the upstream AppDir layout, overlay this fork and pack with appimagetool."""
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
root=Path(__file__).resolve().parents[2]
subprocess.run(['python3',str(root/'extensions/build/prepare-appimage.py')],check=True)
appdir=root/'build/appimage/Shotcut.AppDir'
bundle=appdir/'usr/bin'
if appdir.exists(): shutil.rmtree(appdir)  # Generated packaging tree, never the runtime seed.
bundle.mkdir(parents=True,exist_ok=True)
# Same layout as packaging/linux/appimage/appimage.yml and the official portable archive.
shutil.copytree(root/'.local-sdk/runtime/Shotcut.app',bundle,dirs_exist_ok=True,symlinks=True)
qml=bundle/'share/shotcut/qml'
if qml.exists():shutil.rmtree(qml)  # Generated AppDir only: remove obsolete upstream QML.
shutil.copytree(root/'build/sdk-install',bundle,dirs_exist_ok=True,symlinks=True)
if not (bundle/'lib/mlt-7/libmltnanotank.so').is_file():
    raise RuntimeError('Native extensions module missing from package')
for name in ['shotcut.png','org.nanotank.Shotcut.png']:
    shutil.copyfile(root/'icons/shotcut-logo-64.png',appdir/name)
shutil.copyfile(root/'icons/shotcut-logo-64.svg',appdir/'org.nanotank.Shotcut.svg')
shutil.copyfile(root/'extensions/build/AppRun',appdir/'AppRun')
(appdir/'AppRun').chmod(0o755)
desktop=(root/'packaging/linux/org.shotcut.Shotcut.desktop').read_text()
desktop=desktop.replace('Name=Shotcut','Name=Shotcut NanoTank').replace('Icon=org.shotcut.Shotcut','Icon=org.nanotank.Shotcut')
(appdir/'org.nanotank.Shotcut.desktop').write_text(desktop)
commit=subprocess.check_output(['git','rev-parse','HEAD'],cwd=root,text=True).strip()
dirty=bool(subprocess.check_output(['git','status','--porcelain'],cwd=root,text=True))
manifest={'repository':'NanoTank/shotcut','commit':commit,'dirty':dirty,
          'dependencies':json.loads((root/'extensions/build/appimage.lock.json').read_text()),
          'runtime_sources':(bundle/'versions').read_text().splitlines()}
(bundle/'nanotank-build.json').write_text(json.dumps(manifest,indent=2)+'\n')
# Keep the runtime's original provenance, and add the actual fork source revision.
with (bundle/'versions').open('a') as f:f.write(f'NanoTank/shotcut {commit} dirty={dirty}\n')
toolroot=root/'.local-sdk/appimagetool'
tool=toolroot/'squashfs-root/AppRun'
if not tool.exists():
    toolroot.mkdir(parents=True,exist_ok=True)
    image=root/'.local-sdk/downloads/appimagetool.AppImage';image.chmod(0o755)
    subprocess.run([str(image),'--appimage-extract'],cwd=toolroot,check=True,stdout=subprocess.DEVNULL)
out=root/'out';out.mkdir(exist_ok=True)
output=out/f'Shotcut-NanoTank-{commit[:8]}-x86_64.AppImage'
env=dict(os.environ,ARCH='x86_64',SOURCE_DATE_EPOCH=subprocess.check_output(
    ['git','show','-s','--format=%ct','HEAD'],cwd=root,text=True).strip())
subprocess.run([str(tool),'-n','--runtime-file',str(root/'.local-sdk/downloads/runtime-x86_64'),
    '--mksquashfs-opt','-processors','--mksquashfs-opt','4',str(appdir),str(output)],check=True,env=env)
sha=hashlib.sha256(output.read_bytes()).hexdigest()
(output.with_suffix('.AppImage.sha256')).write_text(f'{sha}  {output.name}\n')
shutil.copyfile(bundle/'nanotank-build.json',out/'nanotank-build.json')
print(output)
