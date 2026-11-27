#!/bin/bash
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd -P)"
cd "$root"
ffmpeg="$root/dependencies/env/bin/ffmpeg"
ffprobe="$root/dependencies/env/bin/ffprobe"
mkdir -p build/test-media
clip="build/test-media/stage2-pq-bt2020-main10.mp4"
"$ffmpeg" -hide_banner -loglevel error -y -f lavfi \
    -i "nullsrc=size=1920x1080:rate=30,format=yuv420p10le,geq=lum='64+876*X/(W-1)':cb=512:cr=512" \
    -t 1 -c:v libx265 -pix_fmt yuv420p10le -profile:v main10 -color_range tv \
    -color_primaries bt2020 -color_trc smpte2084 -colorspace bt2020nc \
    -bsf:v hevc_metadata=colour_primaries=9:transfer_characteristics=16:matrix_coefficients=9 -movflags +write_colr \
    -x265-params 'log-level=error:pools=2:hdr10=1:colorprim=9:transfer=16:colormatrix=9:master-display=G(8500,39850)B(6550,2300)R(35400,14600)WP(15635,16450)L(10000000,50):max-cll=1000,400' "$clip"
metadata="$("$ffprobe" -v error -count_frames -select_streams v:0 \
    -show_entries stream=codec_name,profile,pix_fmt,color_space,color_transfer,color_primaries,nb_read_frames -of default=nw=1 "$clip")"
printf '%s\n' "$metadata"
for tag in profile='Main 10' color_space=bt2020nc color_transfer=smpte2084 color_primaries=bt2020 nb_read_frames=30; do
    printf '%s\n' "$metadata" | /usr/bin/grep -Fxq "$tag"
done
"$ffmpeg" -hide_banner -nostdin -hwaccel videotoolbox -hwaccel_output_format videotoolbox_vld \
    -i "$clip" -vf 'hwdownload,format=p010le' -an -f null -

deps="$root/dependencies/env"
local_prefix="$root/dependencies/sonoma"
headers="$root/dependencies/libplacebo/3rdparty/Vulkan-Headers/include"
client_build="${CHIAKI_CLIENT_BUILD:-build/hdr120-client}"
xcrun --sdk macosx clang++ -std=gnu++17 -O2 -arch arm64 -mmacosx-version-min=14.0 \
    -I"$local_prefix/include" -I"$headers" -I"$deps/include" tests/stage2-hdr-map.cpp \
    "$client_build/gui/libplacebo-libav-impl.a" \
    -Wl,-rpath,"$local_prefix/lib" -Wl,-rpath,"$deps/lib" -L"$local_prefix/lib" -L"$deps/lib" \
    -lplacebo -lavformat -lavcodec -lavutil -o build/stage2-hdr-map
VK_DRIVER_FILES="$root/dependencies/driver/MoltenVK_icd.json" build/stage2-hdr-map "$clip"
