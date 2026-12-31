#!/usr/bin/env bash
set -euo pipefail
d=${1:?output directory}; mkdir -p "$d"
for spec in 'avc 320x180 yuv420p high' 'avc 480x180 yuv420p high' 'avc 320x240 yuv420p high' 'avc 480x240 yuv420p high' 'avc 320x180 yuv420p10le high10' 'hevc 320x180 yuv420p main' 'hevc 320x180 yuv420p10le main10'; do
  read -r fmt size pix prof <<<"$spec"
  enc=libx264; args=(-x264-params bframes=0:keyint=12:threads=1)
  if [[ $fmt == hevc ]]; then enc=libx265; args=(-x265-params pools=none:frame-threads=1:bframes=0:keyint=12:log-level=error); fi
  ffmpeg -nostdin -v error -filter_threads 1 -f lavfi -i "testsrc2=size=$size:rate=24" -frames:v 48 -an -c:v "$enc" -preset veryfast -pix_fmt "$pix" -profile:v "$prof" -color_range tv -colorspace bt709 -color_trc bt709 -color_primaries bt709 "${args[@]}" -movflags +frag_keyframe+empty_moov+default_base_moof -y "$d/$fmt-$size-$prof.mp4"
done
