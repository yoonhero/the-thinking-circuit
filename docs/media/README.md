# The Thinking Circuit on screen

[English](../../README.md) · [한국어](../../README.ko.md) · [Launch trailer](../../README.md#trailer) · [Making the films](../../film/README.md)

## Gameplay

https://github.com/user-attachments/assets/180647b8-4b7f-4a90-b9b2-9dcf067b3238

[Download the gameplay video](gameplay.mp4?raw=1) · [Download the trailer](trailer.mp4?raw=1)

**[Video review]** The Mac demo, played at normal speed with the game's sound effects. The final puzzle stops just short of the solution.

| Time | On the workbench |
| --- | --- |
| 0:00 | A subtraction fails. Drag one occupied socket onto the other to trade wires. |
| 0:11 | Try the inputs in the opposite order. Rewind the calculation to the bend where the signal goes to zero. |
| 0:27 | Add a second output to the circuit that already picks the larger number. |
| 0:33 | Find the saved sorter in the tray and wire it into XOR. |

## One move

https://github.com/user-attachments/assets/c9b037a6-21f2-43c1-9c6d-e41251453276

**[Video review]** At 0:01 the answer is −2. At 0:02.5 the cursor picks up a wire. At 0:05.5 the answer is 2. This [vertical short](short.mp4?raw=1) illustrates a move in the Mac game.

## The workbench

**[Source]** The four screenshots below come from the [same game build](../../app/DemoInfo.plist.in). Open any image to see the labels at full size.

| [A failed case](../../app/results/release-0.1.17/screenshots/02-reversed.png) | [Two outputs](../../app/results/release-0.1.17/screenshots/04-relu.png) |
| --- | --- |
| ![Crossed inputs give −2 instead of the target 2.](../../app/results/release-0.1.17/screenshots/02-reversed.png) | ![The sorter sends 1 to the upper output and 3 to the lower one.](../../app/results/release-0.1.17/screenshots/04-relu.png) |
| **[The same circuit as a part](../../app/results/release-0.1.17/screenshots/05-reuse.png)** | **[Stepping through three sorters](../../app/results/release-0.1.17/screenshots/06-replay.png)** |
| ![The named sorter is wired into XOR.](../../app/results/release-0.1.17/screenshots/05-reuse.png) | ![Replay controls under the optional three-number sorting circuit.](../../app/results/release-0.1.17/screenshots/06-replay.png) |

**[Video review]** In the [English](../../app/results/release-0.1.17/navigation-en.mp4?raw=1) and [Korean](../../app/results/release-0.1.17/navigation-ko.mp4?raw=1) control clips, the player changes the input at 0:01.35, leaves the board at 0:03.68 and resumes the same case at 0:05.80.

**[Source]** The [capture program](../../film/capture/tap.mm) sends scripted input to the SDL handler and records the game's Metal output on isolated boards. It draws the pointer at the input coordinates. The trailer combines these shots with motion graphics and an original score. [Recording and editing notes](../../film/README.md)
