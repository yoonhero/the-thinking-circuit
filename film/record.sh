#!/bin/bash
set -euo pipefail
export SDL_VIDEO_DRIVER=no-video-allowed
ulimit -c 0
cd "$(dirname "$0")/.."
export SDKROOT="$(xcrun --sdk macosx --show-sdk-path)"
cmake --build app/build --target campaign_test --parallel 6
python film/capture/build.py app/build film/build
cd film/build
test -x ./tap
dest=shots
mkdir -p shots store cues
./tap --cues
take() {
  local id=$1 orig=$2 density=$3 x=$4 y=$5 w=$6 h=$7 first=$8 last=$9
  echo "Begin $id"
  ./tap "$orig" "$density" "$x" "$y" "$w" "$h" "$first" "$last" 3>&1 >"$dest/cue$id.txt" 2>&1 |
    ffmpeg -nostdin -xerror -v error -y -f rawvideo -pixel_format bgra -video_size "$((w*density))x$((h*density))" -framerate 60 -i pipe:0 -an -pix_fmt bgr24 -c:v libx264rgb -threads 6 -crf 0 -preset veryfast -g 30 -movflags +faststart "$dest/$id.mp4" || { cat "$dest/cue$id.txt"; exit 1; }
  cat "$dest/cue$id.txt"
  if [[ $dest == shots ]]; then
    if [[ $orig == $id ]]; then
      awk '$1 == "cue" {print $2,$3}' "$dest/cue$id.txt" > "$dest/$id.events"
    else
      diff -u "$dest/cue$orig.txt" "$dest/cue$id.txt"
    fi
  fi
  local info
  info=$(ffprobe -v error -select_streams v -show_entries stream=width,height,nb_frames -of csv=p=0 "$dest/$id.mp4")
  echo "$info"
  [[ "$info" = "$((w*density)),$((h*density)),$((last-first+1))" ]]
}
take 1 1 3 0 0 1280 720 0 243
take 2 2 3 0 0 1280 720 0 363
take 3 3 3 0 0 1280 720 0 243
take 4 1 9 768 235 512 288 189 243
take 5 3 8 160 360 640 360 0 45
take 6 2 7 704 60 576 324 60 89
take 7 2 7 320 102 640 360 0 12
take 8 1 6 256 163 768 432 0 25

dest=store
take 4 4 2 0 0 1280 720 0 659
take 5 5 2 0 0 1280 720 0 959
take 6 6 2 0 0 1280 720 0 389
take 7 7 2 0 0 1280 720 0 149
take 8 8 2 0 0 1280 720 0 239
take 9 9 2 0 0 1280 720 0 429
take 10 10 2 0 0 1280 720 0 539
take 11 11 2 0 0 1280 720 0 539
python ../capture/store-edit.py
