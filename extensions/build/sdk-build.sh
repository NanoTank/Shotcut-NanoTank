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
SZ_QT=/root/Qt/6.10.3/gcc_64
[[ "$($SZ_QT/bin/qmake -query QT_VERSION)" == 6.10.3 ]]
SZ_MLT_OVERLAY="$(python3 extensions/build/mlt_overlay.py)"
export PKG_CONFIG_PATH=/work/.local-sdk/sdk-pkgconfig
SZ_MLT=/work/.local-sdk/sources/mlt-0926a754fcb85b0a1a61a89c56e2a03ff3ea8270
SZ_MLT_OPTIONS=()
while read -r name; do SZ_MLT_OPTIONS+=("-D${name}=OFF"); done < <(sed -n 's/^option(\(MOD_[A-Z0-9]*\).*/\1/p' "$SZ_MLT/CMakeLists.txt")
# Configure the exact source only to generate its standard export header.
if [[ ! -f .local-sdk/mlt-config/src/framework/mlt_export.h ]]; then
  cmake -S "$SZ_MLT" -B .local-sdk/mlt-config -G Ninja \
    -DCLANG_FORMAT=OFF -DBUILD_TESTING=OFF "${SZ_MLT_OPTIONS[@]}"
fi
cmake -S . -B build/integration-sdk -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo \
  -DSHOTCUT_VERSION=26.11.15 -DCLANG_FORMAT=OFF -DCMAKE_PREFIX_PATH="$SZ_QT" \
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

cmake --install build/integration-sdk --prefix /work/build/integration-install
python3 extensions/build/mlt_overlay.py --install /work/build/integration-install
