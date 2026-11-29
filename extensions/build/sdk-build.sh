#!/bin/bash
# Copyright (C) 2026 NanoTank.
# SPDX-License-Identifier: GPL-3.0-or-later
# Runs *inside* the pinned official upstream image, with only this checkout mounted.
set -euo pipefail
cd /work
# Direct container invocations must not create another root-owned build tree.
if [[ "$(id -u)" == 0 ]]; then
  chmod o+x /root
  exec setpriv --reuid="$(stat -c %u /work)" --regid="$(stat -c %g /work)" --clear-groups /bin/bash "$0" "$@"
fi
read -r SZ_QT_VERSION SZ_MLT_COMMIT SZ_SHOTCUT_VERSION < <(
  python3 -c 'import json; lock = json.load(open("extensions/build/appimage.lock.json")); print(lock["qt"], lock["mlt_commit"], lock["shotcut_version"])'
)
SZ_QT="/root/Qt/$SZ_QT_VERSION/gcc_64"
[[ "$("$SZ_QT/bin/qmake" -query QT_VERSION)" == "$SZ_QT_VERSION" ]]
SZ_INSTALL="/work/${1:-build/integration-install}"
SZ_MLT_OVERLAY="$(python3 extensions/build/mlt_overlay.py)"
export PKG_CONFIG_PATH=/work/.local-sdk/sdk-pkgconfig
SZ_MLT="/work/.local-sdk/sources/mlt-$SZ_MLT_COMMIT"
SZ_MLT_OPTIONS=()
while read -r name; do SZ_MLT_OPTIONS+=("-D${name}=OFF"); done < <(sed -n 's/^option(\(MOD_[A-Z0-9]*\).*/\1/p' "$SZ_MLT/CMakeLists.txt")
# Configure the exact source only to generate its standard export header.
SZ_LOCK_SHA="$(sha256sum extensions/build/appimage.lock.json | cut -d' ' -f1)"
SZ_FRESH=()
if [[ ! -f build/integration-sdk/.appimage-lock || $(<build/integration-sdk/.appimage-lock) != "$SZ_LOCK_SHA" ]]; then
  SZ_FRESH=(--fresh)
fi
if (( ${#SZ_FRESH[@]} )) || [[ ! -f .local-sdk/mlt-config/src/framework/mlt_export.h ]]; then
  cmake "${SZ_FRESH[@]}" -S "$SZ_MLT" -B .local-sdk/mlt-config -G Ninja \
    -DCLANG_FORMAT=OFF -DBUILD_TESTING=OFF "${SZ_MLT_OPTIONS[@]}"
fi
cmake "${SZ_FRESH[@]}" -S . -B build/integration-sdk -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo \
  -DSHOTCUT_VERSION="$SZ_SHOTCUT_VERSION" -DCLANG_FORMAT=OFF -DCMAKE_PREFIX_PATH="$SZ_QT" \
  -DCMAKE_C_FLAGS=-I/work/.local-sdk/mlt-config/src/framework \
  -DCMAKE_CXX_FLAGS=-I/work/.local-sdk/mlt-config/src/framework \
  -DCMAKE_INSTALL_PREFIX=/work/build/integration-install \
  -DCMAKE_INSTALL_LIBDIR=lib -DSHOTCUT_EXTENSIONS_TESTS=ON \
  -DCMAKE_BUILD_RPATH="/work/.local-sdk/runtime/Shotcut.app/lib;$SZ_QT/lib"
cmake --build build/integration-sdk --parallel "${SHOTCUT_JOBS:-6}"
python3 extensions/build/repository.py /work/build/integration-sdk --mlt-overlay "$SZ_MLT_OVERLAY"
QT_PLUGIN_PATH=/work/.local-sdk/runtime/Shotcut.app/lib/qt6 \
MLT_DATA=/work/.local-sdk/runtime/Shotcut.app/share/mlt-7 \
MLT_PROFILES_PATH=/work/.local-sdk/runtime/Shotcut.app/share/mlt-7/profiles \
LD_LIBRARY_PATH=/work/.local-sdk/runtime/Shotcut.app/lib \
ctest --test-dir build/integration-sdk --output-on-failure

cmake --install build/integration-sdk --prefix "$SZ_INSTALL"
python3 extensions/build/mlt_overlay.py --install "$SZ_INSTALL"
printf "%s\n" "$SZ_LOCK_SHA" > build/integration-sdk/.appimage-lock
