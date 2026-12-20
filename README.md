# The Thinking Circuit · Pixel showcase

[Download for Apple silicon](https://github.com/yoonhero/the-thinking-circuit/releases/download/showcase-v0.1.17-build.20/The-Thinking-Circuit-Showcase-0.1.17-20-macOS-arm64.zip) · [Release notes](https://github.com/yoonhero/the-thinking-circuit/releases/tag/showcase-v0.1.17-build.20) · [한국어](README.ko.md)

Turn off one square in a letter. A bridge disappears. Turn off the same square in an 8 and you get a different digit.

## S-1 · The last bridge

![An H on a three-by-five grid. A second grid shows how far the ink can travel from the first lit square.](docs/bridge.png)

Click the middle of the H. Now choose **Compare**. Both boards have ten lit squares. Why can the ink reach every square on just one of them?

## S-2 · Reading the ink

![The circuit compares an 8 with ten fixed digits and counts the squares that differ.](docs/digit.png)

Click the middle of the 8, then try a corner instead. The circuit counts mismatches against ten fixed patterns. **Gap** tells you how close the runner-up came. On a tie, the lower digit wins.

## Play on Mac

**0.1.17 · Build 20** runs on Apple silicon Macs with Metal and macOS 13 or later. Extract the ZIP and open **The Thinking Circuit Showcase.app**. It opens in Korean. Choose **설정 → Switch to English**. Both exhibits are ready to play. They save separately from the [tutorial demo](https://github.com/yoonhero/the-thinking-circuit/releases/tag/demo-v0.1.22-build.29).

The app is signed ad hoc. It has no Developer ID signature or Apple notarization. macOS may block it. Keep your security settings in place. See [START-HERE.txt](START-HERE.txt) for controls.

## Build this version

This tag contains the Mac showcase sources. The shared project also defines a tutorial target. Choose **showcase** to build the pixel exhibits. You need Xcode, Git, Python 3, CMake 3.24+, Ninja and nlohmann_json 3.10+. CMake fetches SDL3 and SDL3_ttf on first use.

```sh
git clone --depth 1 --branch showcase-v0.1.17-build.20 https://github.com/yoonhero/the-thinking-circuit.git ttc-showcase
cd ttc-showcase
export SDKROOT="$(xcrun --sdk macosx --show-sdk-path)"
cmake -G Ninja -S app -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 6
cmake --build build --target showcase --parallel 6
ctest --test-dir build --output-on-failure -j 2
build/exhibit_test all
```

The last command checks each of the 32,768 possible grids against an independent answer for each exhibit. The app is in `build/`.

To verify a download, run `shasum -a 256 -c The-Thinking-Circuit-Showcase-0.1.17-20-macOS-arm64.zip.sha256` next to both downloaded files. [Bundle hashes](bundle.sha256) cover the released app and guide. Local signatures may differ.

[Main project](https://github.com/yoonhero/the-thinking-circuit) · [Tutorial demo](https://github.com/yoonhero/the-thinking-circuit/releases/tag/demo-v0.1.22-build.29)
