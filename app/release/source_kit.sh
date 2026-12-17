#!/bin/sh
# Only the build inputs for the native demo and its tests. No repository metadata or player state.
set -eu
here=$(CDPATH= cd "$(dirname "$0")" && pwd)
mkdir -p "${1:?Choose an output directory}"
out=$(CDPATH= cd "$1" && pwd)
cd "$here/../.."
version=$(plutil -extract CFBundleShortVersionString raw -o - app/DemoInfo.plist.in)
name="The-Thinking-Circuit-Demo-$version-source"
test ! -e "$out/$name.zip" && test ! -e "$out/$name.zip.sha256" || exit 1
tmp=$(mktemp -d "$out/.source.XXXXXX")
trap 'rm -rf "$tmp"' EXIT
src="$tmp/$name"
brand=docs/design/brand/thinking-circuit/type
mkdir -p "$src/app/windows" "$src/app/art" "$src/app/scripts" "$src/app/licenses" "$src/app/release" "$src/core" "$src/$brand"
cp app/CMakeLists.txt app/DemoInfo.plist.in app/*.cpp app/*.hpp app/*.mm "$src/app/"
cp app/art/*.svg app/art/relu.svg.in app/art/icon.png "$src/app/art/"
cp app/licenses/*.txt "$src/app/licenses/"
cp app/windows/*.cpp app/windows/*.hpp app/windows/*.cmake app/windows/*.rc.in app/windows/*.manifest.in app/windows/icon.ico \
  app/windows/Play.txt app/windows/*.py "$src/app/windows/"
cp app/scripts/package_demo.sh app/scripts/summarize_latency.py app/scripts/test_summarize_latency.py "$src/app/scripts/"
cp app/release/prepare.py app/release/test_prepare.py app/release/steam-entitlements.plist app/release/first-play.txt "$src/app/release/"
cp core/CMakeLists.txt core/*.cpp core/*.hpp "$src/core/"
cp "$brand/07.svg" "$src/$brand/"
cp app/release/source-build.ko.md "$src/README.md"
ditto --norsrc -c -k --keepParent "$src" "$tmp/$name.zip"
(cd "$tmp" && unzip -tq "$name.zip" && shasum -a 256 "$name.zip" > "$name.zip.sha256")
mv "$tmp/$name.zip" "$tmp/$name.zip.sha256" "$out/"
