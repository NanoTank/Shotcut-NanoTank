#!/bin/bash
# Copyright (C) 2026 NanoTank.
# SPDX-License-Identifier: GPL-3.0-or-later
set -euo pipefail
cd -- "$(dirname -- "$0")/../.."
python3 extensions/build/prepare-appimage.py "$@"
SZ_IMAGE="$(python3 -c 'import json; print(json.load(open("extensions/build/appimage.lock.json"))["sdk_image"])')"
docker run --rm --network none -e SZ_UID="$(id -u)" -e SZ_GID="$(id -g)" \
  --entrypoint /bin/bash -e SHOTCUT_JOBS="${SHOTCUT_JOBS:-6}" \
  -v "$PWD:/work" -w /work "$SZ_IMAGE" -c 'chmod o+x /root; exec setpriv --reuid="$SZ_UID" --regid="$SZ_GID" --clear-groups /bin/bash extensions/build/sdk-build.sh'
python3 extensions/build/package-appimage.py
