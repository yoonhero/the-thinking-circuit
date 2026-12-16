#!/bin/bash
set -euo pipefail
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 VECLIB_MAXIMUM_THREADS=1 PYTHONDONTWRITEBYTECODE=1
dest="${1:-$(dirname "$0")/build/exports}"
mkdir -p "$dest/Edit"
dest="$(cd "$dest" && pwd)"
cd "$(dirname "$0")"
name="$dest/The-Thinking-Circuit"
input=(-nostdin -hide_banner -v error -xerror -y -f rawvideo -pixel_format bgra -framerate 60)
color="flags=lanczos+accurate_rnd:in_range=full:out_color_matrix=bt709:out_range=tv,format=yuv420p,setparams=range=tv:color_primaries=bt709:color_trc=bt709:colorspace=bt709"
h264=(-c:v libx264 -preset medium -crf 14 -g 120 -bf 3 -pix_fmt yuv420p -profile:v high
      -colorspace bt709 -color_primaries bt709 -color_trc bt709 -tag:v avc1
      -video_track_timescale 60000 -movflags +faststart+write_colr -metadata "title=The Thinking Circuit Demo"
      -c:a aac -aac_coder fast -b:a 320k -ar 48000 -ac 2)

python score.py "$dest/Edit/Launch.wav"
python score.py --short "$dest/Edit/Short.wav"
python score.py --music-only "$dest/Edit/Theme.wav"
python score.py --short --music-only "$dest/Edit/Short-Theme.wav"

# Both widescreen encodes use the same original graphics and sound.
python film.py --width 3840 --samples 5 |
  ffmpeg "${input[@]}" -video_size 3840x2160 -i pipe:0 -i "$dest/Edit/Launch.wav" \
    -filter_complex_threads 4 -filter_complex \
    "[0:v]split=2[a][b];[a]scale=3840:2160:$color[full];[b]scale=1920:1080:$color[hd]" \
    -map '[full]' -map 1:a:0 "${h264[@]}" -threads 8 -level:v 5.2 "$name-Launch-4K.mp4" \
    -map '[hd]' -map 1:a:0 "${h264[@]}" -threads 4 -level:v 4.2 "$name-Launch-1080p.mp4"

# Distinct composition, 2x oversampling for the diagonal and circular strokes.
python film.py --vertical --width 2160 --samples 5 |
  ffmpeg "${input[@]}" -video_size 2160x3840 -i pipe:0 -i "$dest/Edit/Short.wav" \
    -filter_threads 4 -vf "scale=1080:1920:$color" \
    "${h264[@]}" -threads 6 -level:v 4.2 "$name-Short-9x16.mp4"

# The thumbnail of the short poses its question without showing the repair.
ffmpeg -nostdin -v error -y -ss 30.6 -i "$name-Launch-4K.mp4" -frames:v 1 -pix_fmt rgb24 "$dest/Edit/Cover-16x9.png"
ffmpeg -nostdin -v error -y -ss 1.91 -i "$name-Short-9x16.mp4" -frames:v 1 -pix_fmt rgb24 "$dest/Edit/Cover-9x16.png"
cp Watch.html "$dest/Watch.html"
python verify.py "$dest" | tee "$dest/Edit/verification.txt"
