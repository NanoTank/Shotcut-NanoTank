#!/bin/bash
# Copyright (C) 2026 NanoTank.
# SPDX-License-Identifier: GPL-3.0-or-later
set -euo pipefail
SZ_ROOT="$(cd -- "$(dirname -- "$0")/../.." && pwd)"
SZ_DATA="${SHOTCUT_NANOTANK_APPDATA:-$SZ_ROOT/appdata}"
export XDG_CONFIG_HOME="$SZ_DATA/config"
export XDG_DATA_HOME="$SZ_DATA/data"
export XDG_CACHE_HOME="$SZ_DATA/cache"
export XDG_STATE_HOME="$SZ_DATA/state"
mkdir -p "$XDG_CONFIG_HOME" "$XDG_DATA_HOME" "$XDG_CACHE_HOME" "$XDG_STATE_HOME"
unset LD_LIBRARY_PATH QT_PLUGIN_PATH QML2_IMPORT_PATH QML_IMPORT_PATH
export MLT_REPOSITORY="$SZ_ROOT/build/local/extensions/repository"
export MLT_DATA=/usr/share/mlt-7
export MLT_PROFILES_PATH=/usr/share/mlt-7/profiles
export LD_LIBRARY_PATH="$SZ_ROOT/staging/lib"
exec "$SZ_ROOT/staging/bin/shotcut" --appdata "$SZ_DATA" --noupgrade "$@"
