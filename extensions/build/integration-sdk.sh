#!/bin/bash
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
# Inside the pinned SDK container, separate output from all existing review builds.
set -euo pipefail
cd /work
export PKG_CONFIG_PATH=/work/.local-sdk/sdk-pkgconfig
cmake -S . -B build/integration-sdk -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo \
  -DSHOTCUT_VERSION=26.10.26 -DCLANG_FORMAT=OFF -DCMAKE_PREFIX_PATH=/root/Qt/6.10.3/gcc_64 \
  -DCMAKE_C_FLAGS=-I/work/.local-sdk/mlt-config/src/framework \
  -DCMAKE_CXX_FLAGS=-I/work/.local-sdk/mlt-config/src/framework \
  -DCMAKE_INSTALL_PREFIX=/work/build/integration-install -DCMAKE_INSTALL_LIBDIR=lib \
  -DSHOTCUT_EXTENSIONS_TESTS=ON \
  -DCMAKE_BUILD_RPATH='/work/.local-sdk/runtime/Shotcut.app/lib;/root/Qt/6.10.3/gcc_64/lib'
cmake --build build/integration-sdk --parallel "${SHOTCUT_JOBS:-6}"
python3 extensions/build/repository.py /work/build/integration-sdk
cmake --install build/integration-sdk
