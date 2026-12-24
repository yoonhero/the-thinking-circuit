<picture>
  <source media="(prefers-reduced-motion: reduce)" srcset="docs/media/title.png">
  <img src="docs/media/title.gif" alt="The Thinking Circuit. Swapping the two wires changes 1 − 3 into 3 − 1 and the output from −2 to 2." width="100%">
</picture>

<p align="center">
  <a href="#trailer">Trailer</a> ·
  <a href="docs/media/README.md#gameplay">Gameplay</a> ·
  <a href="#windows-build-from-source">Windows build from source</a> ·
  <a href="#play-on-macos">Mac&nbsp;playtests</a> ·
  <a href="README.ko.md" lang="ko">한국어</a>
</p>

The last puzzle in **The Thinking Circuit** gives you two parts. One is a minus sign. **You built the other.**

A few puzzles earlier, you were dragging a single wire across the board. Then you wired up a circuit that sorts two numbers, gave it a name, and saved it. Now the whole thing fits in the tray next to the minus sign.

Can you wire those two parts to make **XOR**? The inputs are bits. You want a 1 only when they differ.

## One wire short

An earlier puzzle asks you to send the larger of two numbers to the right. The bent part is a **ReLU**. Positive numbers pass through. Negative numbers come out as zero.

The plus sign needs a 2, and there’s a 2 sitting at the end of the ReLU. If you connect them, will the circuit still work when the inputs trade places?

![An unfinished circuit. The difference 3 − 1 goes through the ReLU. Its output is 2. The plus sign has 1 on one input and a free socket on the other.](app/results/release-0.1.17/try.png)

<details>
<summary><strong>Try (1, 3)</strong> and see what changes</summary>

Now the difference is −2. The ReLU turns it into 0, and the lower wire already carries 3. The same connection gives you 3 + 0.

![The same workbench with inputs reversed. The bend turns −2 into 0 and the open sum reads 3 + □ = 3.](app/results/release-0.1.17/changed.png)

</details>

To wire two parts together, drag from a **circle** to a **square**. Press <kbd>Space</kbd> to check every input case. If one fails, select it and choose **Inspect**. Step through the calculation with <kbd>←</kbd> and <kbd>→</kbd> to see where the numbers went wrong.

The [tutorial map](app/results/release-0.1.17/map-en.png) has five puzzles and two optional branches. Keep up to three drafts per puzzle. Click the house to save and return to the title. **Continue** reopens the same circuit and input. [See how it works (9s MP4)](app/results/release-0.1.17/navigation-en.mp4?raw=1)

## Trailer

Listen for the four opening notes. At 0:16 the sorter plays them back in pairs, lower note first.

https://github.com/user-attachments/assets/2af16a62-0262-4786-8c1e-fe8db3d8d4f8

[Trailer&nbsp;·&nbsp;32s&nbsp;MP4](docs/media/trailer.mp4?raw=1) · [Gameplay&nbsp;·&nbsp;46s](docs/media/README.md#gameplay) · [One&nbsp;move&nbsp;·&nbsp;10s](docs/media/README.md#one-move)

## Windows build from source

The releases do not include a Windows binary. GitHub’s **Code → Download ZIP** contains the source. Open the extracted project folder in [MSYS2 UCRT64](https://www.msys2.org/docs/environments/) with the x86-64 GCC toolchain, CMake 3.24+, Ninja, Git and Python 3. The first configuration downloads libraries and fonts.

```sh
cmake -S app -B build-win -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-win --target demo --parallel 4
```

Extract `build-win/The-Thinking-Circuit-Windows-x64.zip` and run **The Thinking Circuit Demo.exe** next to the `art` folder. Choose **Start tutorial → One Wire → Build circuit**. Use Ctrl + Z to undo and Ctrl + G to keep a circuit in your library for later puzzles. Your drafts and settings are in `%APPDATA%\The Thinking Circuit\Demo`.

The Windows executable is unsigned. We cross-compiled it on Linux and tested it under Wine 10. Native Windows builds and hardware tests are still pending. [Build and test notes](docs/development.md#windows-x64-데모) · [Moving saves between Windows and macOS](docs/development.md#저장본-옮기기) · [Porting research](docs/research/windows-port.md) (in Korean)

## Play on macOS

- [**Tutorial demo · Build 30** · Apple silicon and Intel](https://github.com/yoonhero/the-thinking-circuit/releases/tag/demo-v0.1.22-build.30) — Start with one wire and build your way to XOR. The eight pieces of **Snap Fit 2** follow your progress.
- [**E1 test candidate · Build 31 RC1**](https://github.com/yoonhero/the-thinking-circuit/releases/tag/demo-v0.1.22-build.31-e1.rc1) — Try faster repeated checks on the same circuit. This build starts with a separate save folder and leaves builds 29 and 30 untouched.
- [**Pixel showcase** · Apple silicon](https://github.com/yoonhero/the-thinking-circuit/releases/tag/showcase-v0.1.17-build.20) — Erase a square from an H or an 8. See which connections and digits change.

Build 30 keeps your build 29 drafts and sound settings. The showcase uses separate saves. All three Mac playtests are signed ad hoc and lack Apple notarization. Gatekeeper rejected builds 30 and 31 RC1 in command-line checks on macOS 27.3. Keep your security settings in place. [Build the soundtrack edition from its tag](https://github.com/yoonhero/the-thinking-circuit/blob/demo-v0.1.22-build.30/README.md#build-this-version).

### Build from main

To build from source, you need macOS 13 or later with Metal, Xcode, Git, Python 3 and CMake 3.24+. The first build downloads SDL3 and SDL3_ttf. CMake uses a local nlohmann_json 3.10+ if available and fetches 3.11.3 otherwise. Homebrew users can install both tools with `brew install cmake nlohmann-json`.

```sh
git clone https://github.com/yoonhero/the-thinking-circuit.git
cd the-thinking-circuit
export SDKROOT="$(xcrun --sdk macosx --show-sdk-path)"
cmake -S app -B app/build -DCMAKE_BUILD_TYPE=Release
cmake --build app/build --target demo --parallel 8
```

Open **The Thinking Circuit Demo.app** in `app/build/`. Choose **Start tutorial → One Wire → Build circuit**. To play in Korean, choose [**Settings → Language → 한국어로 전환**](app/results/release-0.1.17/settings-en.png). The demo saves to `~/Library/Application Support/The Thinking Circuit/Demo/`.

[Build and test notes](docs/development.md) · [Film and music source](film/README.md) · [Design notebook](docs/README.md)
