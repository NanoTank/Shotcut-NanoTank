#!/usr/bin/env bash
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
set -euo pipefail

tool_dir=$(CDPATH= cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
if ! read -r expected filename < "$tool_dir/runtime.sha256" ||
   [[ ! $expected =~ ^[0-9a-f]{64}$ || ! $filename =~ ^Shotcut-NanoTank-[[:alnum:]-]+-x86_64\.AppImage$ ]]; then
    printf '%s\n' 'Die Zuordnung zur Shotcut-Laufzeit fehlt oder ist ungültig.' >&2
    exit 1
fi
image=$(realpath -e -- "$tool_dir/../$filename") || {
    printf '%s\n' 'Das Shotcut-Abnahme-AppImage fehlt neben dem Diagnoseordner.' >&2
    exit 1
}
if ! printf '%s  %s\n' "$expected" "$image" | sha256sum --status -c -; then
    printf '%s\n' 'Die gebündelte Laufzeit konnte nicht verifiziert werden.' >&2
    exit 1
fi

scratch=$(mktemp -d "${TMPDIR:-/tmp}/nanotank-cadence.XXXXXXXX")
trap 'rm -rf -- "$scratch"' EXIT
cd -- "$scratch"
if command -v unsquashfs >/dev/null 2>&1; then
    offset=$("$image" --appimage-offset)
    unsquashfs -quiet -no-progress -offset "$offset" -processors 4 -d "$scratch/runtime" "$image" \
        usr/bin/bin/ffmpeg usr/bin/bin/ffprobe usr/bin/lib usr/bin/share/shotcut/cadence-python
    bundle="$scratch/runtime/usr/bin"
else
    "$image" --appimage-extract >/dev/null
    bundle="$scratch/squashfs-root/usr/bin"
fi
unset LD_LIBRARY_PATH LD_PRELOAD TCL_LIBRARY TK_LIBRARY
"$bundle/share/shotcut/cadence-python/bin/python3" -IB "$tool_dir/window.py" "$bundle" &
gui_pid=$!
trap 'kill -TERM "$gui_pid" 2>/dev/null || true' HUP INT TERM
while true; do
    status=0
    wait "$gui_pid" || status=$?
    if ! kill -0 "$gui_pid" 2>/dev/null; then
        exit "$status"
    fi
done
