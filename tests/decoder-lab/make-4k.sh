#!/usr/bin/env bash
set -euo pipefail
d=${1:?scratch directory}; mkdir -p "$d"
for fps in 30 60; do for fmt in avc hevc; do for pix in yuv420p yuv420p10le; do
  codec=libx264; opts=(-x264-params threads=1:keyint=12:bframes=0)
  if [[ $fmt == hevc ]]; then codec=libx265; opts=(-x265-params pools=none:frame-threads=1:wpp=0:log-level=error:keyint=12:bframes=0); fi
  ffmpeg -nostdin -loglevel error -filter_threads 1 -f lavfi -i "testsrc2=size=3840x2160:rate=$fps" -frames:v 24 -an -c:v "$codec" -preset ultrafast -pix_fmt "$pix" "${opts[@]}" -colorspace bt709 -color_range tv -color_trc bt709 -movflags +frag_keyframe+empty_moov+default_base_moof -y "$d/$fmt-$pix-${fps}fps.mp4"
done; done; done
