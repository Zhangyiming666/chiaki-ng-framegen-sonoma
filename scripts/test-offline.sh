#!/bin/bash
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd -P)"
cd "$root"
deps="$root/dependencies/env"
local_prefix="$root/dependencies/sonoma"
headers="$root/dependencies/libplacebo/3rdparty/Vulkan-Headers/include"
qt_include="$deps/include/qt6"
export VK_DRIVER_FILES="$root/dependencies/driver/MoltenVK_icd.json"
mkdir -p "$root/build"
xcrun --sdk macosx clang++ -std=gnu++17 -O2 -arch arm64 -mmacosx-version-min=14.0 \
    -I"$local_prefix/include" -I"$headers" -I"$deps/include" \
    -I"$qt_include" -I"$qt_include/QtCore" -I"$root/framegen-fork/gui/include" \
    -Wl,-rpath,"$local_prefix/lib" -Wl,-rpath,"$deps/lib" -L"$local_prefix/lib" -L"$deps/lib" \
    "$root/tests/framegen-offline.cpp" "$root/framegen-fork/gui/src/frameinterpolator.cpp" \
    -lplacebo -lQt6Core -o "$root/build/framegen-offline"
"$root/build/framegen-offline"
