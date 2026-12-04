#!/bin/sh
# Low-complexity synthetic Ultra HD clip for software decode and seek regression.
set -eu
dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
ffmpeg -hide_banner -loglevel error -y -f lavfi \
  -i "testsrc2=size=480x270:rate=12:duration=5" \
  -vf 'scale=3840:2160:flags=neighbor' -an -threads 2 \
  -c:v libx264 -preset ultrafast -crf 38 -g 12 -pix_fmt yuv420p \
  "$dir/codec-4k.mp4"
