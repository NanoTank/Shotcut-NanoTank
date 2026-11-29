#!/bin/bash
# Copyright (C) 2026 NanoTank.
# SPDX-License-Identifier: GPL-3.0-or-later
set -euo pipefail
cd -- "$(dirname -- "$0")/../.."
python3 extensions/build/prepare-sdk.py "$@"
SZ_PREFIX="$PWD/.local-sdk/usr"
export PKG_CONFIG_PATH="$SZ_PREFIX/lib/x86_64-linux-gnu/pkgconfig"
cmake -S . -B build/local -G Ninja -DCMAKE_MAKE_PROGRAM=/usr/bin/ninja \
  -DSHOTCUT_VERSION=26.11.15 -DCMAKE_BUILD_TYPE=RelWithDebInfo -DCLANG_FORMAT=OFF \
  -DCMAKE_PREFIX_PATH="$SZ_PREFIX" -DQt6_DIR="$SZ_PREFIX/lib/x86_64-linux-gnu/cmake/Qt6" \
  -DCMAKE_CXX_FLAGS="-I$SZ_PREFIX/include" \
  -DXKB_LIBRARY=/usr/lib/x86_64-linux-gnu/libxkbcommon.so.0 -DXKB_INCLUDE_DIR="$SZ_PREFIX/include" \
  -DCMAKE_INSTALL_PREFIX="$PWD/staging" -DCMAKE_INSTALL_LIBDIR=lib \
  -DSHOTCUT_EXTENSIONS_TESTS=ON
cmake --build build/local --parallel "${SHOTCUT_JOBS:-6}"
cmake --install build/local
python3 extensions/build/repository.py
