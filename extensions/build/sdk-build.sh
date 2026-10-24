#!/bin/bash
# Runs *inside* the pinned official upstream image, with only this checkout mounted.
set -euo pipefail
cd /work
SZ_QT=/root/Qt/6.10.3/gcc_64
[[ "$($SZ_QT/bin/qmake -query QT_VERSION)" == 6.10.3 ]]
export PKG_CONFIG_PATH=/work/.local-sdk/sdk-pkgconfig
SZ_MLT=/work/.local-sdk/sources/mlt-0926a754fcb85b0a1a61a89c56e2a03ff3ea8270
SZ_MLT_OPTIONS=()
while read -r name; do SZ_MLT_OPTIONS+=("-D${name}=OFF"); done < <(sed -n 's/^option(\(MOD_[A-Z0-9]*\).*/\1/p' "$SZ_MLT/CMakeLists.txt")
# Configure the exact source only to generate its standard export header.
cmake -S "$SZ_MLT" -B .local-sdk/mlt-config -G Ninja \
  -DCLANG_FORMAT=OFF -DBUILD_TESTING=OFF "${SZ_MLT_OPTIONS[@]}"
cmake -S . -B build/sdk -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo \
  -DSHOTCUT_VERSION=26.10.22 -DCLANG_FORMAT=OFF -DCMAKE_PREFIX_PATH="$SZ_QT" \
  -DCMAKE_C_FLAGS=-I/work/.local-sdk/mlt-config/src/framework \
  -DCMAKE_CXX_FLAGS=-I/work/.local-sdk/mlt-config/src/framework \
  -DCMAKE_INSTALL_PREFIX=/work/build/appimage/Shotcut.AppDir/usr/bin \
  -DCMAKE_INSTALL_LIBDIR=lib -DSHOTCUT_EXTENSIONS_TESTS=ON \
  -DCMAKE_BUILD_RPATH="/work/.local-sdk/runtime/Shotcut.app/lib;$SZ_QT/lib"
cmake --build build/sdk --parallel "${SHOTCUT_JOBS:-6}"
python3 extensions/build/repository.py /work/build/sdk
MLT_DATA=/work/.local-sdk/runtime/Shotcut.app/share/mlt-7 \
MLT_PROFILES_PATH=/work/.local-sdk/runtime/Shotcut.app/share/mlt-7/profiles \
LD_LIBRARY_PATH=/work/.local-sdk/runtime/Shotcut.app/lib \
ctest --test-dir build/sdk --output-on-failure

cmake --install build/sdk --prefix /work/build/sdk-install
