#!/bin/bash
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd -P)"
cd "$root"
export LC_ALL=en_US.UTF-8
deps="$root/dependencies/env"
local_prefix="$root/dependencies/sonoma"
headers="$root/dependencies/libplacebo/3rdparty/Vulkan-Headers/include"
qt="$root/dependencies/qt-sonoma"
sdk="$(xcrun --sdk macosx --show-sdk-path)"
mkdir -p build "$local_prefix"
export PATH="$deps/bin:$PATH"
export SDKROOT="$sdk" MACOSX_DEPLOYMENT_TARGET=14.0
export CC=/usr/bin/clang CXX=/usr/bin/clang++
export PKG_CONFIG="$root/scripts/pkg-config-sonoma"
export PKG_CONFIG_LIBDIR="$local_prefix/lib/pkgconfig:$deps/lib/pkgconfig:$deps/share/pkgconfig"
unset PKG_CONFIG_PATH
if [[ ! -e "$qt/include/QtGui/QVulkanInstance" ]]; then
    echo "Build the local Vulkan-enabled Qt first with scripts/build-qt.sh" >&2
    exit 1
fi

if [[ ! -f "$root/build/placebo/build.ninja" ]]; then
    meson setup "$root/build/placebo" "$root/dependencies/libplacebo" \
        --prefix="$local_prefix" --libdir=lib --buildtype=release --wrap-mode=nodownload \
        -Dvulkan=enabled -Dvk-proc-addr=enabled -Dshaderc=enabled -Dtests=false -Ddemos=false
fi
meson compile -C "$root/build/placebo"
meson install -C "$root/build/placebo" --no-rebuild

cmake -S framegen-fork -B build/client -G Ninja \
    -DCMAKE_BUILD_TYPE=Release -DCHIAKI_SONOMA_BUILD=ON \
    -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=14.0 \
    -DCMAKE_OSX_SYSROOT="$sdk" "-DCMAKE_PREFIX_PATH=$qt;$local_prefix;$deps" \
    "-DCMAKE_C_FLAGS=-I\"$headers\"" "-DCMAKE_CXX_FLAGS=-I\"$headers\"" \
    -DQt6_DIR="$qt/lib/cmake/Qt6" -DVulkan_INCLUDE_DIR="$headers" \
    -DVulkan_LIBRARY="$deps/lib/libvulkan.dylib" -DPKG_CONFIG_EXECUTABLE="$PKG_CONFIG" -DOPENSSL_ROOT_DIR="$deps" \
    -DPYTHON_EXECUTABLE="$deps/bin/python" -DCHIAKI_ENABLE_CLI=OFF \
    -DCHIAKI_ENABLE_STEAMDECK_NATIVE=OFF -DCHIAKI_USE_SYSTEM_NANOPB=OFF \
    -DCHIAKI_USE_SYSTEM_JERASURE=OFF -DCHIAKI_LIB_MINIUPNPC_EXTERNAL_PROJECT=ON
cmake --build build/client --parallel "${CHIAKI_BUILD_JOBS:-$(sysctl -n hw.ncpu)}"
ctest --test-dir build/client --output-on-failure
