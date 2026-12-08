# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Stage a standalone launcher next to the pinned existing AppImage."""
import argparse
from pathlib import Path
import shutil
import tempfile


HERE = Path(__file__).resolve().parent
PROTOTYPES = HERE.parents[1]/"prototypes"
TOOL_FILES = ("local_only.py", "measure.py", "phase_statistics.py", "start.sh", "window.py")
MODULES = {
    "adaptive-cadence-phase2": ("observe.py",),
    "adaptive-cadence-phase3": ("evidence.py", "quick_decode.py", "quick_evidence.py"),
}


def stage(destination):
    destination = destination.resolve()
    destination.parent.mkdir(parents=True, exist_ok=True)
    if destination.exists() or destination.is_symlink():
        raise FileExistsError("Choose a new staging directory")
    with tempfile.TemporaryDirectory(dir=destination.parent, prefix=".cadence-stage-") as directory:
        staged = Path(directory)/"tool"
        staged.mkdir()
        for name in TOOL_FILES:
            shutil.copyfile(HERE/name, staged/name)
        (staged/"start.sh").chmod(0o755)
        for directory_name, names in MODULES.items():
            target = staged/"modules"/directory_name
            target.mkdir(parents=True)
            for name in names:
                shutil.copyfile(PROTOTYPES/directory_name/name, target/name)
        staged.rename(destination)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("destination", type=Path)
    stage(parser.parse_args().destination)
