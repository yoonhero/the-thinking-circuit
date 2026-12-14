#!/bin/sh
# The selected Trace artwork is the master for the cover.
set -eu
cd "$(dirname "$0")/../art"
brand=../../docs/design/brand/thinking-circuit
rsvg-convert icon.svg -o icon.png
relu=$(sed 's/@active@/1/g' relu.svg.in | base64)
sed -e "s|wordmark.svg|data:image/svg+xml;base64,$(base64 -i "$brand/type/07.svg")|" \
    -e "s|sub.svg|data:image/svg+xml;base64,$(base64 -i sub.svg)|" \
    -e "s|add.svg|data:image/svg+xml;base64,$(base64 -i add.svg)|" \
    -e "s|relu-on.svg|data:image/svg+xml;base64,$relu|" cover.svg.in |
  rsvg-convert -o "$brand/cover.png"
