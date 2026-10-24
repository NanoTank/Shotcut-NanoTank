#!/usr/bin/python3
"""Build a project-local union repository; never copy into host MLT directories."""
from pathlib import Path
import subprocess
import sys
root = Path(__file__).resolve().parents[2]
build = Path(sys.argv[1]).resolve() if len(sys.argv)>1 else root/'build/local'
lib = Path(subprocess.check_output(['pkg-config','--variable=libdir','mlt-framework-7'],text=True).strip())
repo = build/'extensions/repository'
repo.mkdir(parents=True,exist_ok=True)
module = build/'extensions/libmltnanotank.so'
for source in list((lib/'mlt-7').glob('*.so'))+[module]:
    if source.name=='libmltnanotank.so' and source!=module: continue
    target = repo/source.name
    if target.is_symlink() and target.resolve()==source.resolve():continue
    if target.exists() or target.is_symlink():raise RuntimeError(f'Unexpected file: {target}')
    target.symlink_to(source)
print(repo)
