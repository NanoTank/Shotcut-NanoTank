#!/bin/bash
# Copyright (C) 2026 NanoTank.
# SPDX-License-Identifier: GPL-3.0-or-later
# Run in the pinned Shotcut SDK with this repository mounted at /work.
set -euo pipefail
cd /work

if [[ $(id -u) == 0 ]]; then
    chmod o+x /root
    exec setpriv --reuid="$(stat -c %u /work)" --regid="$(stat -c %g /work)" \
        --clear-groups /bin/bash "$0" "$@"
fi

variant=${1:-fork}
sanitizer=${2:-none}
case "$variant" in
    fork) source_path=/work ;;
    stable|master)
        source_path=${NANOTANK_TIMELINE_UPSTREAM_SOURCE:-/work/build/timeline-diagnostics/upstream/$variant}
        ;;
    *) printf 'Expected fork, stable or master\n' >&2; exit 2 ;;
esac
case "$sanitizer" in
    none) sanitizer_flags="" ;;
    address|undefined)
        sanitizer_flags="-fsanitize=$sanitizer -fno-omit-frame-pointer -fno-sanitize-recover=all"
        ;;
    *) printf 'Expected none, address or undefined\n' >&2; exit 2 ;;
esac

read -r qt_version shotcut_version < <(
    python3 -c 'import json; d = json.load(open("extensions/build/appimage.lock.json")); print(d["qt"], d["shotcut_version"])'
)
qt="/root/Qt/$qt_version/gcc_64"
work=${NANOTANK_TIMELINE_BUILD_ROOT:-/work/build/timeline-diagnostics}
key="$variant-$sanitizer"
build="$work/build-$key"
runtime="$work/runtime-$key"
mlt_include=/work/.local-sdk/mlt-config/src/framework
export PKG_CONFIG_PATH=/work/.local-sdk/sdk-pkgconfig
test -f "$mlt_include/mlt_export.h"
test -f "$source_path/src/main.cpp"

options=()
if [[ $variant == fork ]]; then
    options+=(-DSHOTCUT_EXTENSIONS_TESTS=ON)
else
    # The source directories are disposable git archives of official revisions.
    # Inject exactly the same environment-gated harness as in the fork build.
    cp /work/extensions/tests/timeline_diagnostics.cpp "$source_path/src/"
    if ! grep -q NANOTANK_TIMELINE_DIAGNOSTICS "$source_path/src/main.cpp"; then
        sed -i '/^        result = a.exec();/i\        if (qEnvironmentVariableIsSet("NANOTANK_TIMELINE_DIAGNOSTICS")) {\n            extern void timelineDiagnostics(MainWindow *);\n            timelineDiagnostics(a.mainWindow);\n        }' "$source_path/src/main.cpp"
        printf '\ntarget_sources(shotcut PRIVATE timeline_diagnostics.cpp)\n' >> "$source_path/src/CMakeLists.txt"
    fi
    timeline_qml="$source_path/src/qml/views/timeline/timeline.qml"
    if ! grep -q 'objectName: "timelineTracksFlickable"' "$timeline_qml"; then
        sed -i '/id: tracksFlickable/a\                    objectName: "timelineTracksFlickable"' "$timeline_qml"
    fi
fi
if [[ $sanitizer != none ]]; then
    options+=("-DCMAKE_C_FLAGS_RELWITHDEBINFO=-O1 -g1 -DNDEBUG"
              "-DCMAKE_CXX_FLAGS_RELWITHDEBINFO=-O1 -g1 -DNDEBUG")
fi

cmake -S "$source_path" -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo \
    -DSHOTCUT_VERSION="$shotcut_version" -DCLANG_FORMAT=OFF -DCMAKE_PREFIX_PATH="$qt" \
    -DCMAKE_C_FLAGS="-I$mlt_include $sanitizer_flags" \
    -DCMAKE_CXX_FLAGS="-I$mlt_include $sanitizer_flags" \
    -DCMAKE_EXE_LINKER_FLAGS="$sanitizer_flags" -DCMAKE_SHARED_LINKER_FLAGS="$sanitizer_flags" \
    -DCMAKE_INSTALL_LIBDIR=lib "${options[@]}"
cmake --build "$build" --target shotcut --parallel "${SHOTCUT_JOBS:-6}"

mkdir -p "$runtime/bin" "$runtime/share/shotcut"
install -m 755 "$build/src/shotcut" "$runtime/bin/shotcut"
if [[ $sanitizer == address ]]; then
    sanitizer_lib=$(c++ -print-file-name=libasan.so)
elif [[ $sanitizer == undefined ]]; then
    sanitizer_lib=$(c++ -print-file-name=libubsan.so)
fi
if [[ $sanitizer != none ]]; then
    mkdir -p "$runtime/lib"
    sanitizer_lib=$(readlink -f "$sanitizer_lib")
    soname=$(objdump -p "$sanitizer_lib" | awk '$1 == "SONAME" { print $2 }')
    test -n "$soname"
    install -m 644 "$sanitizer_lib" "$runtime/lib/$soname"
fi
# Use relative links so the layout works inside the SDK and on the host.
for pair in qml:src/qml filter-sets:filter-sets voices:voices elements:elements; do
    name=${pair%%:*}
    source=${pair#*:}
    relative=$(realpath --relative-to="$runtime/share/shotcut" "$source_path/$source")
    ln -sfn "$relative" "$runtime/share/shotcut/$name"
done
