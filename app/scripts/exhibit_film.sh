#!/bin/sh
# Reproduce the two 30 fps silent takes from native Metal frames.
set -eu
exe="${1:?path to the built executable}"
out="${2:?new capture directory}"
SDL_VIDEO_DRIVER=no-video-allowed "$exe" --script exhibit-film --state-dir "$out"
for id in S-1 S-2; do
  ffmpeg -v error -framerate 30 -i "$out/$id-%03d.bmp" -frames:v 120 -c:v libx264 -crf 12 -pix_fmt yuv420p -movflags +faststart "$out/$id-clean.mp4"
  ffmpeg -v error -xerror -i "$out/$id-clean.mp4" -f null -
  test "$(ffprobe -v error -select_streams v -show_entries stream=nb_frames -of csv=p=0 "$out/$id-clean.mp4")" = 120
done
for file in "$out"/*.bmp; do
  case "$file" in *-[0-9][0-9][0-9].bmp) continue;; esac
  sips -s format png "$file" --out "${file%.bmp}.png" >/dev/null
done
