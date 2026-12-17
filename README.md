<picture>
  <source media="(prefers-reduced-motion: reduce)" srcset="docs/media/title.png">
  <img src="docs/media/title.gif" alt="The Thinking Circuit. Swapping the two wires changes 1 − 3 into 3 − 1 and the output from −2 to 2." width="100%">
</picture>

<p align="center">
  <a href="#trailer">Trailer</a> ·
  <a href="docs/media/README.md#gameplay">Gameplay</a> ·
  <a href="#play-on-windows">Windows&nbsp;demo</a> ·
  <a href="#play-on-macos">Mac&nbsp;demo</a> ·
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

## Trailer

Listen for the four opening notes. At 0:16 the sorter plays them back in pairs, lower note first.

https://github.com/user-attachments/assets/2af16a62-0262-4786-8c1e-fe8db3d8d4f8

[Trailer&nbsp;·&nbsp;32s&nbsp;MP4](docs/media/trailer.mp4?raw=1) · [Gameplay&nbsp;·&nbsp;46s](docs/media/README.md#gameplay) · [One&nbsp;move&nbsp;·&nbsp;10s](docs/media/README.md#one-move)

## Play on Windows

This repository contains the source for the Windows x64 demo. If you already have the ZIP, extract it and run **The Thinking Circuit Demo.exe** beside the `art` folder. Choose **Start tutorial → One Wire → Build circuit**. Use Ctrl + G to save a circuit and Ctrl + Z to undo. Your progress is stored in `%APPDATA%\The Thinking Circuit\Demo`.

To build the ZIP, open the repository root in an MSYS2 UCRT64 shell with x86-64 GCC, CMake 3.24+, Ninja, Git and Python 3.

```sh
cmake -S app -B build-win -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-win --target demo --parallel 4
```

The first build downloads dependencies. Extract `build-win/The-Thinking-Circuit-Windows-x64.zip` to play. The build has been tested by cross-compiling on Linux and running the Windows executable under Wine. See the [build notes](docs/development.md#windows-x64-데모) and [porting research](docs/research/windows-port.md) in Korean.

## Play on macOS

The demo is a single-player circuit puzzle game. The [tutorial map](app/results/release-0.1.17/map-en.png) has five puzzles and two optional branches. Keep up to three drafts per puzzle. Click the house to save and return to the title. **Continue** reopens the same circuit and input. [See how it works (9s MP4)](app/results/release-0.1.17/navigation-en.mp4?raw=1)

To build from source, you need macOS 13 or later with Metal, Xcode, Git, Python 3, CMake 3.24+ and nlohmann_json 3.10+. Homebrew users can install the last two with `brew install cmake nlohmann-json`. The first build downloads SDL3 and SDL3_ttf.

```sh
git clone https://github.com/yoonhero/the-thinking-circuit.git
cd the-thinking-circuit
export SDKROOT="$(xcrun --sdk macosx --show-sdk-path)"
cmake -S app -B app/build -DCMAKE_BUILD_TYPE=Release
cmake --build app/build --target demo --parallel 8
```

Open **The Thinking Circuit Demo.app** in `app/build/`. Choose **Start tutorial → One Wire → Build circuit**. The game starts in English. To play in Korean, choose [**Settings → Language → 한국어로 전환**](app/results/release-0.1.17/settings-en.png).

[Build and test notes](docs/development.md) · [Film and music source](film/README.md) · [Design notebook](docs/README.md)
