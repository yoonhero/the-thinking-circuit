#!/bin/sh
# Assemble store media only. The notarized Steam depot has its own content root.
set -eu
here=$(CDPATH= cd "$(dirname "$0")" && pwd)
out=${1:?Choose an output directory}
version=$(plutil -extract CFBundleShortVersionString raw -o - "$here/../DemoInfo.plist.in")
archive="The-Thinking-Circuit-Demo-$version-Steam-kit.zip"
media="$here/../results/release-$version"
mkdir -p "$out"
if test -e "$out/Steam" || test -e "$out/$archive" || test -e "$out/$archive.sha256"; then
  echo "Use a new directory. An earlier Steam kit is still present." >&2
  exit 1
fi
tmp=$(mktemp -d "$out/.steam.XXXXXX")
trap 'rm -rf "$tmp"' EXIT
kit="$tmp/Steam"
mkdir -p "$kit"/trailer "$kit"/screenshots "$kit"/tools
cp "$here"/steam/*.txt "$here"/steam/index.html "$here"/steam/README.md "$kit/"
cp "$here"/prepare.py "$here"/steam-entitlements.plist "$here"/first-play.txt "$kit/tools/"
cp "$media"/screenshots/*.png "$kit/screenshots/"
python3 "$here/steam_art.py" "$kit"

movie="$kit/trailer/The-Thinking-Circuit-Demo.mp4"
ffmpeg -nostdin -v error -i "$media/trailer-master.mov" -c:v libx264 -preset medium -threads 6 \
  -pix_fmt yuv420p -r 30 -colorspace bt709 -color_trc bt709 -color_primaries bt709 \
  -b:v 7000k -minrate 7000k -maxrate 7000k -bufsize 14000k -x264-params nal-hrd=cbr:force-cfr=1:keyint=60 \
  -af 'pan=stereo|c0=c0|c1=c0' -c:a aac -ar 48000 -b:a 192k -movflags +faststart "$movie"
ffmpeg -nostdin -v error -ss 32.75 -i "$movie" -frames:v 1 "$kit/trailer/poster.png"
ditto --norsrc -c -k --keepParent "$kit" "$tmp/$archive"
(cd "$tmp" && unzip -tq "$archive" && shasum -a 256 "$archive" > "$archive.sha256")
mv "$kit" "$tmp/$archive" "$tmp/$archive.sha256" "$out/"
