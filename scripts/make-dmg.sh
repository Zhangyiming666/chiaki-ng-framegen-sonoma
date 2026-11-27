#!/bin/bash
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd -P)"
cd "$root"
export LC_ALL=en_US.UTF-8
product=Chiaki-ng-FrameGen-Sonoma
dist="${CHIAKI_DIST:-releases/hdr120-throughput/dist}"
output="$root/$dist/$product-arm64.dmg"
app="$root/$dist/$product.app"
stage="$(mktemp -d "$root/build/dmg-stage.XXXXXX")"
volume="$stage/volume"
attached=0
cleanup() {
    if [[ "$attached" == 1 ]]; then
        hdiutil detach "$volume" >/dev/null || return
    fi
    rm -rf "$stage"
}
trap cleanup EXIT
mkdir "$volume"

/usr/bin/codesign --verify --deep "$app"
# The Desktop's File Provider may synthesize kHasBundle on the source directory.
# Copy to the image filesystem without Finder/resource metadata.
hdiutil create -quiet -size 600m -type SPARSE -fs HFS+ -volname "Chiaki-ng FrameGen Sonoma" \
    "$stage/writable.sparseimage"
hdiutil attach -quiet -nobrowse -mountpoint "$volume" "$stage/writable.sparseimage"
attached=1
/usr/bin/ditto --noextattr --norsrc "$app" "$volume/$product.app"
/usr/bin/codesign --verify --deep --strict "$volume/$product.app"
hdiutil detach -quiet "$volume"
attached=0

hdiutil convert -quiet -ov -format UDZO "$stage/writable.sparseimage" -o "$output"
hdiutil verify "$output"
hdiutil attach -quiet -readonly -nobrowse -mountpoint "$volume" "$output"
attached=1
/usr/bin/codesign --verify --deep --strict "$volume/$product.app"
hdiutil detach -quiet "$volume"
attached=0
(cd "$root/$dist/.." && shasum -a 256 "$(basename "$dist")/$product-arm64.dmg") > "$output.sha256"
