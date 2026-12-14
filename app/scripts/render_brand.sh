#!/bin/sh
# Run on macOS with librsvg. Embed the actual gate vectors at the requested size.
set -eu
cd "$(dirname "$0")/../art"
for asset in neuristor wordmark add sub; do
  test -s "$asset.svg"
done
sed "s|neuristor.svg|data:image/svg+xml;base64,$(base64 -i neuristor.svg)|" icon.svg.in |
  rsvg-convert -o icon.png
relu=$(sed 's/@active@/1/g' relu.svg.in | base64)
sed -e "s|wordmark.svg|data:image/svg+xml;base64,$(base64 -i wordmark.svg)|" \
    -e "s|sub.svg|data:image/svg+xml;base64,$(base64 -i sub.svg)|" \
    -e "s|add.svg|data:image/svg+xml;base64,$(base64 -i add.svg)|" \
    -e "s|relu-on.svg|data:image/svg+xml;base64,$relu|" cover.svg.in |
  rsvg-convert -o ../../docs/design/brand/cover.png
