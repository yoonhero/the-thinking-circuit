# Making the demo films

[Watch the trailer](../README.md#trailer) · [Gameplay and vertical cut](../docs/media/README.md) · [Game source](../app)

**[Source]** The workbench shots come from the Mac game. The transitions, lettering and score are drawn and synthesized here. The recording program sends timed input to the game and draws the pointer at the event coordinates. It opens no game window. The recording profiles and intermediate frames stay under `film/build/`.

## Reproduce the cuts on a Mac

**[Measured on Apple M3 Pro, macOS 27.3]** The reference build used Xcode 26.2, CMake with Unix Makefiles, Python 3.12, uv, FFmpeg and FFprobe 8.0.1. The encoders are libx264, libx264rgb and AAC. Rendering uses the Mac's Avenir Next typeface. Start with the [game build dependencies](../README.md#play-on-macos) and a Metal-capable session.

Run these commands in the repository root. Recording replaces the generated takes. Rendering replaces exports with matching names.

```sh
export SDKROOT="$(xcrun --sdk macosx --show-sdk-path)"
cmake -S app -B app/build -DCMAKE_BUILD_TYPE=Release -G "Unix Makefiles"
uv venv --python 3.12 film/.venv
uv pip install --python film/.venv/bin/python -r film/requirements.txt
source film/.venv/bin/activate
bash film/record.sh
bash film/render.sh
```

**[Source]** Open `film/build/exports/Watch.html` to switch between cuts. The full mixes already contain music. To edit with music alone, use the corresponding theme in place of the full mix.

| Under `film/build/` | Contents |
| --- | --- |
| `release-media/` | Gameplay master, navigation clips and six screenshots |
| `shots/` and `cues/` | Lossless RGB game footage, frame numbers for every interaction, sound samples |
| `exports/` | Widescreen trailer in 4K and 1080p, portrait short and local player |
| `exports/Edit/` | Covers, WAV files and decoded video and audio checks |

## Edit a scene

**[Source]** The [recorder](capture/build.py) uses the compiler and linker settings of the game's `campaign_test` target. Its offscreen renderer is built from a copy of [draw_metal.mm](../app/draw_metal.mm). The clock, camera and pointer are specific to the recording. After changing the workbench layout, check the contact points in [tap.mm](capture/tap.mm) and the crops in [plates.py](plates.py).

**[Video review]** The widescreen cut follows one circuit through three boards.

| Time | Picture and sound |
| --- | --- |
| 0:00–0:08 | [Four dots](opening.py) spread across the paper. The crossed leads give −2. At 0:07.5 a new signal reaches the output. |
| 0:08–0:10 | The 2 climbs the [ReLU](relay.py). A picked string loses the negative half of its waveform. |
| 0:10–0:16 | The player wires the smaller output. The kick follows the four layers of the actual calculation. |
| 0:16–0:23 | The [sorter folds up](sorter.py) and goes back in the tray. The opening notes are sorted in pairs and replayed faster when the part comes out. |
| 0:23–0:32 | Only the two middle cases of [XOR](coda.py) play a note. The four results land on the four i's of [the wordmark](../docs/design/brand/thinking-circuit/type/07.svg). |

**[Source]** The [vertical edit](portrait.py) has its own composition and timing. Both [arrangements](score.py) use one melodic voice shared between the [instruments](instruments.py) and [game cues](../app/cues.cpp). At 120 BPM each beat spans 30 frames and 24,000 samples. [Verification](verify.py) checks the decoded frames, timestamps, loop boundary, levels and the first audio transient against the mix.

**[Measured on Apple M3 Pro, macOS 27.3]** To review a few frames, audition the short or make the animated README title, run these commands after recording.

```sh
python film/film.py --width 384 --cols 3 --beats 1 7 15 17 28 38 47 53 61 --sheet film/build/board.png
python film/score.py --short film/build/short-check.wav
python film/header.py
```

[The website-sized copies](../docs/media/) are separate from the high-resolution exports. The [README animation](header.py) uses the same subtraction part and pointer as the films.
