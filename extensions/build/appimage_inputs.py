# Copyright (C) 2026 NanoTank.
# SPDX-License-Identifier: GPL-3.0-or-later
"""Locations of the pinned AppImage inputs in a checkout."""
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
LOCK_PATH = ROOT / "extensions/build/appimage.lock.json"


def asset_path(filename):
    lock = json.loads(LOCK_PATH.read_text())
    asset = next(asset for asset in lock["assets"] if asset["file"] == filename)
    return ROOT / ".local-sdk/downloads" / asset["sha256"] / filename
