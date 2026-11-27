#!/bin/bash
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd -P)"
cd "$root"
export LC_ALL=en_US.UTF-8
deps="$root/dependencies/env"
prefix="$root/dependencies/qt-sonoma"
headers="$root/dependencies/driver/include"
sdk="$(xcrun --sdk macosx --show-sdk-path)"
jobs="${CHIAKI_BUILD_JOBS:-8}"
export PATH="$deps/bin:$PATH"
export SDKROOT="$sdk" MACOSX_DEPLOYMENT_TARGET=14.0
export CC=/usr/bin/clang CXX=/usr/bin/clang++
export PKG_CONFIG="$root/scripts/pkg-config-sonoma"
export PKG_CONFIG_LIBDIR="$deps/lib/pkgconfig:$deps/share/pkgconfig"
unset PKG_CONFIG_PATH
# Qt checks the Xcode app version even when Ninja uses the standalone CLT.
# Independently enforce Qt 6.8's Apple Clang 15 and macOS 14 SDK floor.
clang_major="$(/usr/bin/clang --version | awk '/^Apple clang version / {split($4, parts, "."); print parts[1]}')"
sdk_major="$(xcrun --sdk macosx --show-sdk-version | cut -d. -f1)"
if [[ -z "$clang_major" ]] || (( clang_major < 15 || sdk_major < 14 )); then
    echo "Qt requires Apple Clang 15+ and a macOS 14+ SDK" >&2
    exit 1
fi
cmake_args=(
    -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$prefix"
    -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=14.0
    -DCMAKE_OSX_SYSROOT="$sdk" -DQT_BUILD_TESTS=OFF -DQT_BUILD_EXAMPLES=OFF
    -DQT_FORCE_WARN_APPLE_SDK_AND_XCODE_CHECK=ON
    -DVulkan_INCLUDE_DIR="$headers" -DVulkan_LIBRARY="$deps/lib/libvulkan.dylib"
)
cmake -S dependencies/qtbase-everywhere-src-6.8.3 -B build/qtbase "${cmake_args[@]}" \
    -DFEATURE_framework=OFF -DFEATURE_vulkan=ON -DFEATURE_icu=OFF -DFEATURE_dbus=OFF \
    -DFEATURE_openssl=OFF -DFEATURE_gssapi=OFF -DFEATURE_sql=OFF
cmake --build build/qtbase --parallel "$jobs"
cmake --install build/qtbase
for module in qtshadertools qtdeclarative qtsvg; do
    cmake -S "dependencies/$module-everywhere-src-6.8.3" -B "build/$module" \
        "${cmake_args[@]}" -DCMAKE_PREFIX_PATH="$prefix"
    cmake --build "build/$module" --parallel "$jobs"
    cmake --install "build/$module"
done
