"""One pitched voice for both the game and the score. Time in beats at 120 BPM."""

import argparse
import re
import subprocess
from functools import lru_cache
from pathlib import Path

import numpy as np
from instruments import BEAT, RATE, bass, filt, paper, rim, string, thud, tine, wood
from scipy import ndimage, signal
from scipy.io import wavfile

ROOT = Path(__file__).resolve().parent / "build"


@lru_cache(None)
def cue(name):
    return np.fromfile(ROOT / "cues" / (name + ".f32"), dtype="<f4")


class Score:
    """A single contact rail. Each new note releases the previous key."""

    def __init__(self, short):
        self.frames = (20 if short else 64) * BEAT
        self.drums = np.zeros((self.frames, 2))
        self.notes = {}

    def strike(self, t, sound, gain, pan=0):
        i = round(BEAT * t)
        v = sound[: self.frames - i] * gain
        self.drums[i : i + len(v)] += v[:, None] * [1 - pan, 1 + pan]

    def rhythm(self, b, kicks=(), back=(), off=(), volume=1):
        for t in kicks:
            self.strike(b + t, thud(), 0.465 * volume * (1 if t % 1 == 0 else 0.83))
        for j, t in enumerate(back):
            self.strike(b + t + 0.014, rim((int(b) + j) % 3), 0.19 * volume * (1 - 0.08 * j), -0.105)
        for j, t in enumerate(off):
            self.strike(b + t + 0.024, paper(j % 6), (0.083 if j % 2 == 0 else 0.058) * volume, 0.148)

    def add(self, t, source, gain, fx=False):
        i = round(t * BEAT)
        assert i not in self.notes, ("two notes on the same sample", t)
        self.notes[i] = (source, gain, fx)

    def line(self, b, instrument, events, level=0.344):
        for dt, n, length, *v in events:
            self.add(b + dt, instrument(n, length), level * (v[0] if v else 1))

    def game(self, b, name):
        gain = {
            "pass": 1.56,
            "miss": 1.32,
            "pick": 1.68,
            "plug": 2.08,
            "place": 1.22,
            "connect": 1.45,
            "output": 1.94,
            "save": 1.29,
            "blocked": 1.93,
        }
        self.add(b, cue(name), 2.94 if name.startswith("layer") else gain[name], True)

    def native(self):
        for clip, start in enumerate((8, 20, 40), 1):
            for row in (ROOT / "shots" / f"{clip}.events").read_text().splitlines():
                f, event = row.split()
                b = start + int(f) / 30
                self.game(b, event)
                if clip == 2 and event.startswith("layer"):
                    self.strike(b, thud(), 0.221 + 0.023 * int(event[-1]))
                    self.strike(b + 0.647, paper(3, True), 0.051, 0.085)

    def render(self, music_only):
        # Assemble non-overlapping sample intervals. No delayed copy or tail across the loop.
        line = np.zeros(self.frames)
        end = self.frames
        for i in sorted(self.notes, reverse=True):
            sound, gain, fx = self.notes[i]
            n = min(len(sound), end - i)
            assert n > RATE * 0.034, ("crowded onset", i / BEAT, n)
            if not (fx and music_only):
                dst = line[i : i + n]
                dst[:] = sound[:n] * gain
                dst[-720:] *= np.cos(np.linspace(0, np.pi / 2, 720)) ** 2
            end = i
        out = self.drums + line[:, None]
        return 0.91 * np.tanh(1.28 * filt(out, 31, "highpass"))


def positive(n, d):
    return string(n, d, True)


def xor(s, b, step):
    for j, n in enumerate((0, 76, 72, 0)):
        t = b + j * step
        if n:
            s.add(t, wood(n, min(0.419, 0.53 * step)), 0.348)
        else:
            s.game(t, "blocked")


def portrait(s):
    # The same two inputs in opposite orders. Silence on the held plug.
    s.rhythm(0, [0], [], [0.52], 0.88)
    s.line(0, wood, [(0, 72, 0.194), (0.25, 76, 0.776)])
    s.game(1.19, "layer0")
    s.game(2, "miss")
    s.line(3, tine, [(0, 55, 0.346, 0.74), (0.76, 59, 0.689, 0.74)], 0.33)
    s.rhythm(3, [], [1], [0.5], 0.58)
    s.game(5, "plug")
    s.strike(5.78, paper(2, True), 0.081, 0.12)
    s.strike(6.49, rim(1), 0.095)
    s.game(7, "connect")
    s.rhythm(7, [0, 1.53], [1], [0.51, 1.5, 2.51], 0.85)
    s.line(7.78, wood, [(0, 76, 0.197), (0.26, 72, 0.55)])
    s.game(9.134, "layer0")
    s.line(9.753, string, [(0, 67, 0.29), (0.55, 71, 0.429)], 0.258)
    s.game(11, "pass")
    s.strike(11, thud(), 0.225)
    s.rhythm(12.5, [0, 1.52], [0.5, 2.5], [0.254, 1, 2], 0.937)
    s.line(
        12.5,
        wood,
        [
            (0, 76, 0.542),
            (0.759, 72, 0.24, 0.818),
            (1.531, 67, 0.339),
            (2.281, 69, 0.244, 0.826),
            (2.802, 67, 0.325, 0.664),
        ],
    )
    s.game(16.07, "save")
    s.line(16.397, tine, [(0, 64, 0.488), (0.688, 60, 1.356)], 0.346)
    s.strike(17.09, thud(), 0.336)
    s.strike(18.812, paper(1), 0.078, 0.112)
    s.game(19.73, "plug")


def wide(s):
    s.native()
    # The four punches in the paper. Every number has one pitch.
    opening = [
        (0, 76, 0.492),
        (0.75, 72, 0.344, 0.865),
        (1.51, 67, 0.532, 0.933),
        (2.267, 69, 0.309, 0.887),
    ]
    s.line(0, wood, opening, 0.332)
    s.rhythm(0, [0, 1.51, 2.769], [1, 3], [0.5, 1.5, 2.5, 3.547], 0.88)
    s.line(2.82, tine, [(0, 64, 0.322), (0.472, 67, 0.241, 0.799)], 0.296)
    s.game(3.731, "plug")
    # 1,3 at the exact times of the two physical impulses.
    s.line(4, wood, [(0, 72, 0.193), (0.25, 76, 0.592)])
    s.rhythm(4, [0, 1.52], [1], [0.5, 1.5], 0.85)
    s.game(4.89, "place")
    s.line(5.442, tine, [(0, 62, 0.502)], 0.285)
    s.game(6.199, "plug")
    s.game(6.48, "miss")
    s.line(7.26, bass, [(0, 34, 0.481)], 0.278)
    # The tap and the lead reversing are the hook. Leave each one alone.
    s.line(8, tine, [(0, 53, 0.574), (0.748, 60, 0.469, 0.83), (1.5, 64, 0.365)], 0.333)
    s.rhythm(8, [0, 1.545], [1], [0.514], 0.768)
    s.strike(10.49, rim(1), 0.138)
    s.rhythm(11, [0, 1.441], [1], [0.52, 1.84], 0.831)
    s.line(11.331, wood, [(0, 76, 0.2), (0.26, 72, 0.583)])
    s.line(13.033, bass, [(0, 40, 0.321)], 0.234)
    s.strike(14.516, paper(3, True), 0.071)
    s.strike(15, thud(), 0.237)
    # Only the ReLU plays here. The native success figure has finished its ascent.
    s.rhythm(16.5, [0, 1.51, 2.312], [0.5, 2.5], [0.265, 0.966, 1.856, 2.823], 0.871)
    s.line(
        16.493,
        positive,
        [
            (0, 60, 0.418),
            (0.738, 64, 0.363),
            (1.492, 67, 0.247),
            (2.048, 71, 0.183, 0.85),
            (2.313, 72, 0.435),
            (3.072, 67, 0.237, 0.87),
        ],
        0.279,
    )
    # The connections themselves supply the notes.
    s.rhythm(20, [0, 1.5, 2.76], [1, 3], [0.49, 1.523, 3.5], 0.826)
    s.line(20, wood, [(0, 69, 0.54), (1.39, 72, 0.312)], 0.338)
    s.strike(24.034, thud(), 0.369)
    s.strike(25.017, rim(0), 0.137)
    s.strike(31, thud(), 0.266)
    # Four clocked native tones and the actual pass cue from here to 16 seconds.
    # Sort the two pairs and replay the result at 4:3 on the next board.
    for j in (0, 2):
        pair = opening[j : j + 2]
        for (b, _, d, *vel), pitch in zip(pair, sorted(v[1] for v in pair)):
            key = wood(pitch - 12, d + 0.09) * (vel[0] if vel else 1)
            s.add(32 + b, key, 0.331)
            s.add(40 + b * 0.75, signal.resample_poly(key, 3, 4), 0.354)
    s.rhythm(32, [0, 1.54, 2.81], [2], [0.53, 1.53, 2.53], 0.896)
    s.line(35.125, tine, [(0, 60, 0.263), (0.47, 59, 0.236, 0.783)], 0.316)
    s.rhythm(36, [0, 1.393, 2.75], [3], [0.524, 1.961, 3.465], 0.789)
    for j, b in enumerate([36, 36.48, 36.8]):
        s.game(b, "place" if j == 0 else "plug")
    s.game(37.39, "save")
    s.line(38, wood, [(0, 72, 1.133)], 0.324)
    for j in range(4):
        s.strike(38.211 + 0.13 * j, paper(j), 0.061 + 0.011 * j)
        s.strike(39.254 + 0.132 * j, paper(4 - j), 0.108 - 0.014 * j)
    # These hits leave the saved phrase and the real chip contacts on the same voice.
    s.rhythm(40, [0, 1.503, 2.78], [1, 3], [0.5, 1.5, 2.5, 3.5], 0.9)
    s.line(42.32, tine, [(0, 60, 0.285)], 0.263)
    s.line(43.796, wood, [(0, 67, 0.311)], 0.314)
    s.rhythm(44, [0, 1.51], [1], [0.52], 0.737)
    s.line(45.475, wood, [(0, 67, 0.196), (0.257, 72, 0.166)], 0.314)
    s.line(46, tine, [(0, 60, 0.555), (1, 64, 0.578)], 0.328)
    s.rhythm(46, [0, 1], volume=0.783)
    s.game(47.81, "plug")
    # No backing melody under the truth table.
    xor(s, 48, 1)
    s.rhythm(48, [1, 2], [], [1.53, 2.53], 0.787)
    s.rhythm(52, [0, 1.521], [1], [0.53, 1.53], 0.942)
    s.line(
        52,
        string,
        [
            (0, 65, 0.22),
            (0.348, 67, 0.176, 0.865),
            (0.789, 69, 0.197),
            (1.063, 72, 0.31),
            (1.561, 76, 0.316),
        ],
        0.288,
    )
    xor(s, 54.14, 0.153)
    s.line(55.323, tine, [(0, 62, 0.217), (0.328, 65, 0.177, 0.84)], 0.247)
    # The opening returns, slower on its last two notes.
    s.rhythm(56, [0, 1.523, 2.773], [1, 3], [0.53, 1.5, 2.51, 3.516], 0.87)
    s.line(56, wood, opening, 0.344)
    s.line(58.757, wood, [(0, 71, 0.304), (0.55, 67, 0.284, 0.797)], 0.318)
    s.game(60, "save")
    s.rhythm(60, [0, 1.536], volume=0.829)
    s.line(60.398, tine, [(0, 64, 0.434), (0.679, 62, 0.266, 0.741), (1.131, 60, 1.551)], 0.349)
    s.game(63.517, "pick")


def score(short=False, music_only=False):
    s = Score(short)
    if short:
        portrait(s)
    else:
        wide(s)
    return s.render(music_only)


def loud(y):
    r = subprocess.run(
        [
            "ffmpeg",
            "-hide_banner",
            "-nostdin",
            "-f",
            "f32le",
            "-ar",
            "48000",
            "-ac",
            "2",
            "-i",
            "-",
            "-af",
            "ebur128=peak=true",
            "-f",
            "null",
            "-",
        ],
        input=y.astype("<f4").tobytes(),
        capture_output=True,
        check=True,
    )
    s = r.stderr.decode().split("Summary:")[-1]
    return float(re.search(r"I:\s+([-\d.]+)", s)[1]), float(re.search(r"Peak:\s+([-\d.]+)", s)[1])


def master(y):
    db, tp = loud(y)
    x = y * 10 ** ((-14.25 - db) / 20)
    # Leave some room for the AAC encoder.
    v = ndimage.maximum_filter1d(np.abs(x).max(axis=1), size=780, mode="wrap")
    gr = 1 - np.minimum(1, 0.768 / np.maximum(v, 1e-6))
    g = 1 - ndimage.gaussian_filter1d(gr[::24], 5.5, mode="wrap")
    x *= np.interp(np.arange(len(x)) / 24, np.arange(len(g)), g)[:, None]
    yy = x * min(1, 0.786 / np.max(abs(x)))
    # Sub-millisecond zero crossing for one-off playback and loop boundaries.
    edge = np.sin(np.linspace(0, np.pi / 2, 36))[:, None] ** 2
    yy[: len(edge)] *= edge
    yy[-len(edge) :] *= edge[::-1]
    print("premaster LUFS, dBTP", db, tp, "master", loud(yy))
    return yy


if __name__ == "__main__":
    cli = argparse.ArgumentParser()
    cli.add_argument("dest", type=Path)
    cli.add_argument("--short", action="store_true")
    cli.add_argument("--music-only", action="store_true", help="omit game cues and transitions")
    args = cli.parse_args()
    x = master(score(args.short, args.music_only))
    wavfile.write(args.dest, RATE, x.astype(np.float32))
