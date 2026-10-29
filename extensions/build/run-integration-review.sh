#!/bin/bash
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
# Empty project by default; only this review's application data is used.
set -euo pipefail
ROOT="$(cd -- "$(dirname -- "$0")/../.." && pwd)"
REVIEW="$ROOT/out/nanotank-integration"
if [[ ! -f "$REVIEW/APPIMAGE" ]]; then
    echo 'Review AppImage not built; see extensions/docs/NANOTANK-INTEGRATION.md.' >&2
    exit 1
fi
IMAGE_NAME="$(cat "$REVIEW/APPIMAGE")"
[[ "$IMAGE_NAME" != */* && "$IMAGE_NAME" == *.AppImage ]]
IMAGE="$REVIEW/$IMAGE_NAME"
[[ -f "$IMAGE" && -x "$IMAGE" ]]
export SHOTCUT_NANOTANK_APPDATA="$ROOT/build/nanotank-integration-review/appdata"
mkdir -p "$SHOTCUT_NANOTANK_APPDATA"
if [[ ! -f "$SHOTCUT_NANOTANK_APPDATA/shotcut.ini" ]]; then
    printf '[player]\nprofile=atsc_1080p_25\noldVideoOutput=true\n' > "$SHOTCUT_NANOTANK_APPDATA/shotcut.ini"
fi
unset RIFE_SELFTEST SPEEDZOOM_SELFTEST SCROLLTEXT_SELFTEST NANOTANK_INTEGRATION_SELFTEST
unset NANOTANK_PLAYBACK_PROJECT NANOTANK_INTEGRATION_WORK NANOTANK_INTEGRATION_SOURCE
unset LD_LIBRARY_PATH QT_PLUGIN_PATH QML2_IMPORT_PATH QML_IMPORT_PATH
# Supported AppImage runtime fallback; does not require FUSE or install anything.
export APPIMAGE_EXTRACT_AND_RUN=1
exec "$IMAGE" "$@"
