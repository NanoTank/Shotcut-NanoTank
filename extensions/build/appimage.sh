#!/bin/bash
# Copyright (C) 2026 NanoTank.
# SPDX-License-Identifier: GPL-3.0-or-later
set -euo pipefail
cd -- "$(dirname -- "$0")/../.."
echo '==> Verify and prepare pinned downloads'
python3 extensions/build/prepare-appimage.py "$@"
SZ_IMAGE="$(python3 -c 'import json; print(json.load(open("extensions/build/appimage.lock.json"))["sdk_image"])')"
echo '==> Prepare official Docker SDK'
if ! docker image inspect "$SZ_IMAGE" >/dev/null 2>&1; then
  docker pull --platform linux/amd64 "$SZ_IMAGE"
fi
echo '==> Build and test Shotcut NanoTank in the SDK'
mkdir -p build
install_dir="$(mktemp -d build/appimage-install.XXXXXXXX)"
trap 'rmdir "$install_dir" 2>/dev/null || true' EXIT
docker run --rm --network none -e SZ_UID="$(id -u)" -e SZ_GID="$(id -g)" \
  --entrypoint /bin/bash -e SHOTCUT_JOBS="${SHOTCUT_JOBS:-6}" \
  -v "$PWD:/work" -w /work "$SZ_IMAGE" -c 'chmod o+x /root; exec setpriv --reuid="$SZ_UID" --regid="$SZ_GID" --clear-groups /bin/bash extensions/build/sdk-build.sh "$@"' bash "$install_dir"
echo '==> Package AppImage and write checksum and manifest'
python3 extensions/build/package-appimage.py --install "$install_dir" --replace
# The install tree is disposable once packing succeeds. Retain it on failure.
python3 -c 'import shutil, sys; shutil.rmtree(sys.argv[1])' "$install_dir"
