# The Thinking Circuit · Tutorial demo

[Download for Mac](https://github.com/yoonhero/the-thinking-circuit/releases/download/demo-v0.1.22-build.29/The-Thinking-Circuit-Demo-0.1.22-29-macOS-universal.zip) · [Release notes](https://github.com/yoonhero/the-thinking-circuit/releases/tag/demo-v0.1.22-build.29) · [한국어](README.ko.md)

The last puzzle gives you a minus sign and one other part. You made it a few minutes earlier.

Start with one wire. By the fourth puzzle, you’ll have a circuit that sorts two numbers. Give it a name and save it. You’ll find it next to the minus sign when you reach XOR.

![A difference of 2 reaches the bent part. The plus sign has an open input.](docs/one-wire-short.png)

The plus sign needs a 2. Two places on this board can give you one. Will both work if the inputs trade places?

## Play on Mac

**0.1.22 · Build 29** runs on Apple silicon and Intel Macs with Metal and macOS 13 or later. Unzip the download and open **The Thinking Circuit Demo.app**. Choose **Start tutorial → One Wire → Build circuit**. Drag between the circle and the square, then press **Space** to check every input.

This playtest uses an ad hoc signature. It has no Developer ID signature or Apple notarization. macOS may block it. Keep your security settings in place. The demo starts in English and keeps its own drafts and settings. See [START-HERE.txt](START-HERE.txt) for controls in both languages.

## Build this version

This tag contains the build inputs for the Mac demo. The [main project](https://github.com/yoonhero/the-thinking-circuit) also has the design notes, films and Windows work. Use Xcode, Git, Python 3, CMake 3.24+ and nlohmann_json 3.10+. The initial configure step fetches SDL3 and SDL3_ttf.

```sh
git clone --depth 1 --branch demo-v0.1.22-build.29 https://github.com/yoonhero/the-thinking-circuit.git ttc-demo
cd ttc-demo
export SDKROOT="$(xcrun --sdk macosx --show-sdk-path)"
cmake -S app -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"
cmake --build build --parallel 6
cmake --build build --target demo --parallel 6
ctest --test-dir build --output-on-failure -j 2
```

The app is in `build/`. To verify a downloaded copy, open Terminal in the folder containing both release files and run `shasum -a 256 -c The-Thinking-Circuit-Demo-0.1.22-29-macOS-universal.zip.sha256`. [Bundle hashes](bundle.sha256) cover the files inside the published app and its guide. Local builds may have different signatures.

[Try the two pixel exhibits on Apple silicon](https://github.com/yoonhero/the-thinking-circuit/releases/tag/showcase-v0.1.17-build.20)
