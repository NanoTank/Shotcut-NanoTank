# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Assemble the AppImage's private Python and cadence modules from pinned inputs."""
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import shutil
import subprocess
import tarfile
import tempfile
import zipfile

from appimage_inputs import ROOT, LOCK_PATH, asset_path

MODULES = {
    "adaptive-cadence-phase2": ("detect.py", "observe.py", "plan.py"),
    "adaptive-cadence-phase3": ("analysis_engine.py", "approval.py", "artifacts.py", "cadence_statistics.py", "derive.py",
                                "evidence.py", "gui_worker.py", "hypothesis.py", "quick_analysis.py",
                                "native.py", "quick_decode.py", "refine.py", "removal.py",
                                "repair_plan.py", "validate.py"),
}


def unpack_wheel(path, packages):
    with zipfile.ZipFile(path) as wheel:
        for item in wheel.infolist():
            parts = PurePosixPath(item.filename).parts
            if not parts or parts[0] == '/' or '..' in parts:
                raise RuntimeError('Invalid wheel archive member')
            if not parts[0].endswith('.data'):
                wheel.extract(item, packages)


def prepare_python():
    config = json.loads(LOCK_PATH.read_text())["cadence_python"]
    archive, *wheels = (asset_path(name) for name in (config["archive"], *config["wheels"]))
    digest = hashlib.sha256(''.join(asset.parent.name for asset in (archive, *wheels)).encode()).hexdigest()
    runtime = ROOT/'.local-sdk/cadence-python'/digest
    if runtime.is_dir():
        return runtime
    runtime.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=runtime.parent) as temp:
        with tarfile.open(archive) as source:
            source.extractall(temp, filter='data')
        python = Path(temp)/'python'
        packages = python/'lib/python3.13/site-packages'
        for wheel in wheels:
            unpack_wheel(wheel, packages)
        code = ('import cv2,numpy,sys; '
                f'assert sys.version.split()[0]=={config["version"]!r}; '
                f'assert numpy.__version__=={config["numpy"]!r}; '
                f'assert cv2.__version__=={config["opencv"]!r}')
        subprocess.run([python/'bin/python3', '-IB', '-c', code], check=True,
                       env={k: v for k, v in os.environ.items() if not k.startswith('PYTHON')})
        python.rename(runtime)
    return runtime


def install_cadence(bundle):
    share = bundle/'share/shotcut'
    for directory, files in MODULES.items():
        target = share/'cadence'/directory
        target.mkdir(parents=True, exist_ok=True)
        for name in files:
            shutil.copyfile(ROOT/'extensions/prototypes'/directory/name, target/name)
    shutil.copytree(prepare_python(), share/'cadence-python', symlinks=True)


if __name__ == '__main__':
    prepare_python()
