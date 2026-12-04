#!/bin/sh
# Generate a small, rights-free video/audio/subtitle fixture for playback tests.
set -eu
dest=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
printf '1\n00:00:00,000 --> 00:00:02,900\nTrack one\n' >"$work/1.srt"
printf '1\n00:00:00,000 --> 00:00:02,900\nTrack two\n' >"$work/2.srt"
ffmpeg -hide_banner -loglevel error -y \
  -f lavfi -i color=c=0x5f519a:s=160x90:r=12:d=3 \
  -f lavfi -i sine=frequency=440:sample_rate=24000:duration=3 \
  -f lavfi -i sine=frequency=550:sample_rate=24000:duration=3 \
  -i "$work/1.srt" -i "$work/2.srt" \
  -map 0:v -map 1:a -map 2:a -map 3:s -map 4:s \
  -c:v libx264 -pix_fmt yuv420p -c:a aac -b:a 32k -c:s srt \
  -metadata:s:a:0 language=eng -metadata:s:a:0 title='English Mix' \
  -metadata:s:a:1 language=jpn -metadata:s:a:1 title='Japanese Mix' \
  -metadata:s:s:0 language=eng -metadata:s:s:0 title='English Captions' \
  -metadata:s:s:1 language=jpn -metadata:s:s:1 title='Japanese Captions' \
  "$dest/tracks.mkv"
