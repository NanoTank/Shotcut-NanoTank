#!/bin/bash
# Copyright (C) 2026 NanoTank.
# SPDX-License-Identifier: GPL-3.0-or-later
set -euo pipefail

fail() { printf 'Build error: %s\n' "$*" >&2; exit 1; }
cd -- "$(dirname -- "$0")"

[[ $(uname -s) == Linux && $(uname -m) == x86_64 ]] || fail "Use an x86_64 Linux host."
[[ $(id -u) != 0 ]] || fail "Run as a regular user with access to Docker."

missing=()
for command in git curl python3 docker flock; do
    command -v "$command" >/dev/null || missing+=("$command")
done
if ((${#missing[@]})); then
    fail "Missing commands: ${missing[*]}. On Ubuntu install the corresponding packages (Docker: docker.io or docker-ce-cli with a Docker Engine, flock: util-linux)."
fi
python3 -c 'import tarfile; assert hasattr(tarfile, "data_filter")' 2>/dev/null \
    || fail "Install a Python 3 version with tarfile extraction filters (Python 3.12+ or a distribution backport)."
docker info --format '{{.OSType}}' >/dev/null \
    || fail "Start Docker Engine and grant your user access to its socket."

mkdir -p .local-sdk
exec 9>.local-sdk/appimage-build.lock
flock -n 9 || fail "An AppImage build is already running in this checkout."

exec bash extensions/build/appimage.sh --download
