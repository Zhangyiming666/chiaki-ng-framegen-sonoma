#!/bin/bash
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd -P)"
cd "$root"
ffmpeg="$root/dependencies/env/bin/ffmpeg"
ffprobe="$root/dependencies/env/bin/ffprobe"
mkdir -p build/test-media
for profile in 720p-h264 1080p-hevc; do
    case "$profile" in
        720p-h264) size=1280x720; encoder=h264_videotoolbox ;;
        1080p-hevc) size=1920x1080; encoder=hevc_videotoolbox ;;
    esac
    clip="build/test-media/$profile.mp4"
    "$ffmpeg" -hide_banner -loglevel error -y -f lavfi -i "testsrc2=size=$size:rate=30" \
        -t 3 -c:v "$encoder" -pix_fmt nv12 "$clip"
    "$ffprobe" -v error -count_frames -select_streams v:0 \
        -show_entries stream=codec_name,width,height,r_frame_rate,nb_read_frames -of default=nw=1 "$clip"
    "$ffmpeg" -hide_banner -nostdin -hwaccel videotoolbox -hwaccel_output_format videotoolbox_vld \
        -i "$clip" -vf 'hwdownload,format=nv12' -an -f null -
done
