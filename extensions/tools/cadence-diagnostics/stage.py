# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Stage a standalone launcher next to the pinned existing AppImage."""
import argparse
from pathlib import Path
import re
import shutil
import tempfile


HERE = Path(__file__).resolve().parent
PROTOTYPES = HERE.parents[1]/"prototypes"
TOOL_FILES = ("local_only.py", "measure.py", "phase_statistics.py", "start.sh", "window.py")
MODULES = {
    "adaptive-cadence-phase2": ("observe.py",),
    "adaptive-cadence-phase3": ("evidence.py", "quick_decode.py", "quick_evidence.py"),
}


def stage(destination, image):
    destination = destination.resolve()
    image = image.resolve(strict=True)
    if image.parent != destination.parent or not re.fullmatch(r"Shotcut-NanoTank-[A-Za-z0-9-]+-x86_64\.AppImage",
                                                               image.name):
        raise ValueError("Choose a packaged Shotcut AppImage next to the destination")
    expected, name = image.with_suffix(".AppImage.sha256").read_text().split()
    if name != image.name or not re.fullmatch(r"[a-f0-9]{64}", expected):
        raise ValueError("The packaged AppImage checksum is invalid")
    destination.parent.mkdir(parents=True, exist_ok=True)
    if destination.exists() or destination.is_symlink():
        raise FileExistsError("Choose a new staging directory")
    with tempfile.TemporaryDirectory(dir=destination.parent, prefix=".cadence-stage-") as directory:
        staged = Path(directory)/"tool"
        staged.mkdir()
        for name in TOOL_FILES:
            shutil.copyfile(HERE/name, staged/name)
        (staged/"runtime.sha256").write_text(f"{expected}  {image.name}\n")
        shutil.copyfile(PROTOTYPES/"adaptive-cadence-phase3/cadence_statistics.py",
                        staged/"cadence_statistics.py")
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
    parser.add_argument("--image", type=Path, required=True)
    args = parser.parse_args()
    stage(args.destination, args.image)
