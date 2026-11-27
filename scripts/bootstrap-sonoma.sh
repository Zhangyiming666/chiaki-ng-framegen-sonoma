#!/bin/bash
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd -P)"
cd "$root"
export LC_ALL=en_US.UTF-8
mkdir -p downloads dependencies/bootstrap dependencies/driver build dist
if [[ "$(uname -m)" != arm64 || "$(uname -s)" != Darwin ]]; then
    echo "Run this script on an ARM64 Mac." >&2
    exit 2
fi

fetch() {
    local url="$1" file="$2" digest="$3"
    if [[ ! -f "$file" ]] || ! printf '%s  %s\n' "$digest" "$file" | shasum -a 256 -c --status; then
        curl --fail --location --silent --show-error --retry 2 "$url" -o "$file.partial" || return 1
        printf '%s  %s\n' "$digest" "$file.partial" | shasum -a 256 -c || return 1
        mv "$file.partial" "$file"
    fi
}

mamba=dependencies/bootstrap/bin/micromamba
if [[ ! -x "$mamba" ]]; then
    archive=downloads/micromamba-2.5.0-osx-arm64.tar.bz2
    fetch https://micro.mamba.pm/api/micromamba/osx-arm64/2.5.0 "$archive" \
        74d1f250b1505cd4d78728bd8b0b7f0ffbaa660b18042f15f7b610c16102d201
    tar -xjf "$archive" -C dependencies/bootstrap bin/micromamba info/licenses
fi
export MAMBA_ROOT_PREFIX="$root/dependencies/mamba-mirror" MAMBA_NO_BANNER=1
if [[ ! -x "$root/dependencies/env/bin/meson" ]]; then
    "$mamba" create -y --no-rc -p "$root/dependencies/env" --file scripts/conda-osx-arm64.lock
fi

clone_pin() {
    local url="$1" directory="$2" commit="$3"
    if [[ ! -e "$directory/.git" ]]; then
        git clone --no-checkout "$url" "$directory"
        git -C "$directory" checkout --detach "$commit"
    fi
    git -C "$directory" merge-base --is-ancestor "$commit" HEAD
    git -C "$directory" submodule update --init --recursive --jobs 6
}

clone_pin https://github.com/chiaki-ng/chiaki-ng.git upstream e57c8ed86332a2802991ac25ab2e2bf10a6312c3
clone_pin https://github.com/SalihKocaturk/chiaki-ng-60fps.git framegen-fork 153bdce58fb35e1c109bd8f8748e7a02ef077f25
if [[ "$(git -C framegen-fork rev-parse HEAD)" == 153bdce58fb35e1c109bd8f8748e7a02ef077f25 ]]; then
    git -C framegen-fork switch -c sonoma-120-throughput
    git -C framegen-fork -c user.name="Chiaki Sonoma Development" \
        -c user.email="chiaki-sonoma@localhost" am "$root"/patches/*.patch "$root"/patches/stage2/*.patch \
        "$root"/patches/stage3/*.patch "$root"/patches/throughput/*.patch
fi
clone_pin https://github.com/haasn/libplacebo.git dependencies/libplacebo 275f7dea27924cdd34ab2e6c20e448b6bc4fab65

archive=downloads/MoltenVK-1.4.2-macos.tar
fetch https://github.com/KhronosGroup/MoltenVK/releases/download/v1.4.2/MoltenVK-macos.tar \
    "$archive" f95765a6229cb7b915990a2890ce12ebe36a730b021545d3d52ae69ce4c4024e
tar -xf "$archive" -C dependencies/driver --strip-components 5 \
    MoltenVK/MoltenVK/dynamic/dylib/macOS/libMoltenVK.dylib \
    MoltenVK/MoltenVK/dynamic/dylib/macOS/MoltenVK_icd.json
tar -xf "$archive" -C dependencies/driver --strip-components 2 MoltenVK/MoltenVK/include
tar -xf "$archive" -C dependencies/driver --strip-components 1 MoltenVK/LICENSE

qt_source() {
    local module="$1" digest="$2" item="$1-everywhere-src-6.8.3.tar.xz"
    local base="archive/qt/6.8/6.8.3/submodules/$item"
    if [[ ! -f "dependencies/$module-everywhere-src-6.8.3/CMakeLists.txt" ]]; then
        fetch "https://mirrors.tuna.tsinghua.edu.cn/qt/$base" "downloads/$item" "$digest" ||
            fetch "https://download.qt.io/$base" "downloads/$item" "$digest"
        tar -xJf "downloads/$item" -C dependencies
    fi
}
qt_source qtbase 56001b905601bb9023d399f3ba780d7fa940f3e4861e496a7c490331f49e0b80
qt_source qtdeclarative 1f03a2b8f5588b4face7da87926e9b2c1372b3a32157c52df07a75067a9db1af
qt_source qtshadertools f6ec88bf42deba84d8f6b5d0914636ceed4749ccb51d1945b2f79b322b7ecf47
qt_source qtsvg 35eb516460f00f264eb504baa253432384351cf23fb9980a5857190e8deef438
