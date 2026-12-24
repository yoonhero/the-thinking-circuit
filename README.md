# The Thinking Circuit · Tutorial demo

[Mac download and Gatekeeper notice](https://github.com/yoonhero/the-thinking-circuit/releases/tag/demo-v0.1.22-build.31-e1.rc1) · [한국어](README.ko.md) · [Controls](START-HERE.txt) · [Official soundtrack](#official-soundtrack) · [Build 30](https://github.com/yoonhero/the-thinking-circuit/releases/tag/demo-v0.1.22-build.30)

The last puzzle gives you a minus sign and one other part. You made it a few minutes earlier.

Start with one wire. By the fourth puzzle, you’ll have a circuit that sorts two numbers. Give it a name and save it. You’ll find it next to the minus sign when you reach XOR.

![A difference of 2 reaches the bent part. The plus sign has an open input.](docs/one-wire-short.png)

The plus sign needs a 2. Two places on this board can give you one. Will both work if the inputs trade places?

## Play on Mac

**0.1.22 · Build 31 (E1 RC1)** runs on Apple silicon and Intel Macs with Metal and macOS 13 or later. Unzip the Mac test package and open **The Thinking Circuit Demo.app**. Choose **Start tutorial → One Wire → Build circuit**. Drag between the circle and the square, then press **Space** to check every input.

This playtest uses an ad hoc signature. It has no Developer ID signature or Apple notarization. Gatekeeper rejected the app in a command-line check on macOS 27.3. Keep your security settings in place. The demo starts in English on a fresh profile. This candidate starts fresh. Your drafts and settings in builds 29 and 30 stay where they are. See [START-HERE.txt](START-HERE.txt) for controls in both languages.

## What to try in E1

Check your sorter, move a wire, then check again. Try Undo and inspect the first input that failed. E1 reuses a circuit’s execution order across checks, while single previews still follow the original evaluator. If a result looks stale, include the stage and the edit that preceded it in your [report](https://github.com/yoonhero/the-thinking-circuit/issues).

This version saves in `~/Library/Application Support/The Thinking Circuit/E1 Review 31/`. To continue an earlier game, open Build 30.

## Official soundtrack

**The Thinking Circuit — Snap Fit 2** plays by default. Choose **Settings → Sound → Follow stage** to hear the music change as you move through the tutorial. You can also loop a single piece. Press Space after wiring a circuit to hear the calculation take over the melody.

| Board | First piece | Next piece |
| --- | --- | --- |
| Main menu and 1-1 | Snap Fit | Snap Fit |
| 1-2 | Cut Here | Snap Fit |
| 1-3 | Stretch Test | Shift Key |
| 2-1 | On or Off | Plus One |
| 2-2 | Crossbar | Plus One |
| 2-3 | Crossbar | Snap Fit |
| 3-1 | Either Side | Crossbar |

The [program](app/audio.cpp) alternates the pair as long as you stay on the board. The [menu](app/music.hpp) keeps the original save slots and internal filenames. The [checksums](app/release/soundtrack.sha256) identify the approved recordings during testing and packaging.

## Build this version

Use the source for this tag to reproduce the E1 candidate. The [main project](https://github.com/yoonhero/the-thinking-circuit) also has the design notes, films and Windows work. Use Xcode, Git, Python 3, CMake 3.24+ and nlohmann_json 3.10+. The initial configure step fetches SDL3 and SDL3_ttf.

```sh
git clone --depth 1 --branch demo-v0.1.22-build.31-e1.rc1 https://github.com/yoonhero/the-thinking-circuit.git ttc-demo-31-e1
cd ttc-demo-31-e1
export SDKROOT="$(xcrun --sdk macosx --show-sdk-path)"
cmake -S app -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"
cmake --build build --parallel 6
cmake --build build --target demo --parallel 6
ctest --test-dir build --output-on-failure -j 1
```

Open `build/The Thinking Circuit Demo.app`. To create the playtest ZIP, run `python3 app/release/prepare.py mac-test "build/The Thinking Circuit Demo.app" dist-31-e1` on Apple silicon with Rosetta installed. Choose an unused destination. To check the packaged app and guide, run `shasum -a 256 -c /path/to/bundle.sha256` from the folder containing the extracted app and START-HERE.txt. Use the [manifest](bundle.sha256) in this source folder. Local rebuilds can differ in their signatures.

## Reproduce the music

The app already includes the masters. The [score](film/snap_fit_2/score.py) and [synthesizer](film/snap_fit_2/board.py) can also generate the game FLACs, stereo album and MIDI. We used Python 3.12 and FFmpeg 8.0.1. Choose an unused output directory.

```sh
python3.12 -m venv build/music-env
build/music-env/bin/python -m pip install -r film/snap_fit_2/requirements.txt
build/music-env/bin/python film/snap_fit_2/master.py build/ost
diff -qr build/ost/music app/music
```

Each game file holds two channels of accompaniment and a centered melody. For ordinary players use the stereo tracks in `build/ost/FLAC/`. Check the FFmpeg version if the encoded bytes differ.

[Try the two pixel exhibits on Apple silicon](https://github.com/yoonhero/the-thinking-circuit/releases/tag/showcase-v0.1.17-build.20)
