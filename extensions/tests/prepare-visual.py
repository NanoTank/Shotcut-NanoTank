#!/usr/bin/python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Fetch hash-pinned photographic fixtures into ignored build/visual-assets."""
import argparse
import hashlib
import json
from pathlib import Path
import urllib.request

parser = argparse.ArgumentParser()
parser.add_argument('--download', action='store_true')
args = parser.parse_args()
root = Path(__file__).resolve().parents[2]
cache = root/'build/visual-assets'
cache.mkdir(parents=True, exist_ok=True)
for entry in json.loads(Path(__file__).with_name('visual-media.json').read_text()):
    path = cache/entry['file']
    if not path.exists() and args.download:
        with urllib.request.urlopen(entry['url'], timeout=90) as response:
            path.write_bytes(response.read())
    if not path.exists():
        raise SystemExit('Missing visual fixtures: run extensions/tests/prepare-visual.py --download')
    if hashlib.sha256(path.read_bytes()).hexdigest() != entry['sha256']:
        raise SystemExit(f'Unexpected fixture hash: {entry["file"]}')
    print(f'PASS photographic fixture: {entry["file"]} {entry["sha256"]}')
