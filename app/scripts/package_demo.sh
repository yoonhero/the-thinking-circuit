#!/bin/sh
# Finalize the CMake-built macOS app, then validate a relocated copy of the ZIP.
set -eu
app=$1
sdl=$2
ttf=$3
resources="$app/Contents/Resources"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
icons="$tmp/Trace.iconset"
mkdir "$icons"
for size in 16 32 128 256 512; do
  sips -z "$size" "$size" "$resources/art/icon.png" --out "$icons/icon_${size}x${size}.png" >/dev/null
  double=$((size * 2))
  sips -z "$double" "$double" "$resources/art/icon.png" --out "$icons/icon_${size}x${size}@2x.png" >/dev/null
done
iconutil --convert icns "$icons" --output "$resources/Trace.icns"

{
  printf 'SDL\n'
  cat "$sdl/LICENSE.txt"
  printf '\nSDL_ttf\n'
  cat "$ttf/LICENSE.txt"
  printf '\nHarfBuzz\n'
  cat "$ttf/external/harfbuzz/COPYING"
  printf '\nPortions of this software are copyright © 2023 The FreeType Project (www.freetype.org). All rights reserved.\n'
  cat "$ttf/external/freetype/docs/FTL.TXT"
  printf '\nnlohmann/json\n'
  cat "$(dirname "$0")/../licenses/nlohmann-json.txt"
} >"$resources/ThirdPartyNotices.txt"

plutil -lint "$app/Contents/Info.plist"
codesign --force --sign - "$app"
ditto -c -k --keepParent "$app" "$tmp/demo.zip"
ditto -x -k "$tmp/demo.zip" "$tmp/test"
# Launch the relocated bundle by its physical path. Going through the /var
# alias can trigger a sandbox extension warning when AppKit opens the app.
copy="$(CDPATH= cd "$tmp/test" && pwd -P)/$(basename "$app")"
codesign --verify --strict "$copy"
exe=$(plutil -extract CFBundleExecutable raw "$copy/Contents/Info.plist")
test -s "$copy/Contents/Resources/art/trace.svg"
SDL_VIDEO_DRIVER=no-video-allowed "$copy/Contents/MacOS/$exe" --script lobby
SDL_VIDEO_DRIVER=no-video-allowed "$copy/Contents/MacOS/$exe" --script keyboard
SDL_VIDEO_DRIVER=no-video-allowed "$copy/Contents/MacOS/$exe" --script trace
mv "$tmp/demo.zip" "${app%.app}.zip"
