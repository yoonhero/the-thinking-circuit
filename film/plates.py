"""Lossless RGB workbench plates. Frame 0 coincides with a quarter note."""

from collections import OrderedDict
from fractions import Fraction
from functools import lru_cache
from math import pi, sin

import av
import skia as sk
from ink import FIELD, PROJECT, bump, ease, lrp, slide


class Clip:
    def __init__(self, n):
        self.reader = av.open(str(PROJECT / "film/build/shots" / f"{n}.mp4"))
        self.stream = self.reader.streams.video[0]
        self.stream.thread_count = 2
        self.frames = OrderedDict()
        self.cursor = -1
        self.dec = self.reader.decode(self.stream)

    def frame(self, k):
        k = max(0, min(k, self.stream.frames - 1))
        if k not in self.frames:
            if k <= self.cursor or k > self.cursor + 36:
                self.reader.seek(int(Fraction(k, 60) / self.stream.time_base), stream=self.stream)
                self.dec = self.reader.decode(self.stream)
            for fr in self.dec:
                self.cursor = round(fr.pts * fr.time_base * 60)
                if self.cursor >= k:
                    pixels = fr.to_ndarray(format="bgra")
                    self.frames[k] = (
                        sk.Image.fromarray(
                            pixels,
                            sk.ColorType.kBGRA_8888_ColorType,
                            sk.AlphaType.kOpaque_AlphaType,
                            copy=False,
                        ),
                        pixels,
                    )
                    if len(self.frames) > 3:
                        self.frames.popitem(last=False)
                    break
        return self.frames[k][0]


@lru_cache(2)
def clip(n):
    return Clip(n)


def closeup(n, f):
    # Plate, in frame, source rectangle in board points, blend at matched camera positions.
    if n == 1:
        if f < 25:
            return 8, 0, (256, 163, 768, 432), 1 - ease(f, 20, 24)
        if f > 190:
            return 4, 189, (768, 235, 512, 288), ease(f, 190.5, 194)
    if n == 2:
        if f < 11:
            return 7, 0, (320, 102, 640, 360), 1 - ease(f, 6, 9.75)
        if 60 <= f < 90:
            return 6, 60, (704, 60, 576, 324), 1
    if n == 3 and f < 44:
        return 5, 0, (160, 360, 640, 360), 1 - ease(f, 37.5, 40.5)
    return 0, 0, None, 0


def game(p, n, frame, z=1, fx=640, fy=360):
    """Operate a camera on the recorded board. Lock the sensor to the canvas edges."""
    z *= 1.5
    x = min(0, max(p.w - 1280 * z, p.cx - fx * z))
    y = min(0, max(p.h - 720 * z, p.cy - fy * z))
    number, first, rect, detail = closeup(n, frame)
    sample = sk.SamplingOptions(sk.FilterMode.kLinear)
    if detail < 1:
        r = sk.Rect.MakeXYWH(x, y, 1280 * z, 720 * z)
        p.c.drawImageRect(clip(n).frame(round(frame)), r, sample)
    if detail > 0:
        # Exact repeats of the SDL gestures, with 6–9 pixels per point at the insert.
        left, top, w, h = rect
        r = sk.Rect.MakeXYWH(x + left * z, y + top * z, w * z, h * z)
        assert r.left() < 0.01 and r.top() < 0.01 and r.right() > p.w - 0.01 and r.bottom() > p.h - 0.01
        p.c.drawImageRect(
            clip(number).frame(round(frame) - first), r, sample, paint=sk.Paint(Alphaf=detail)
        )


def fix(p, t):
    # Result on beat 7, on both clocks.
    p.fill(FIELD)
    z = 1 + 1.84 * (1 - ease(t, 0, 1.44)) + 0.57 * (ease(t, 1.75, 2.54) - ease(t, 3.37, 4.16))
    x = 640 - 256 * ease(t, 1.42, 1.71)
    arrive = ease(t, 5.52, 7.01)
    z += arrive * 2.58
    return game(p, 1, t * 30, z, 1280 if t >= 5.5 else x, 379)


def sort(p, t):
    # The input wire reaches the subtractor on frame 135, the fork closes on 168.
    # An insert right as the loose lead is grabbed, cut back on contact.
    if 2 <= t < 3:
        return game(p, 2, t * 30, 2.66 - 0.23 * ease(t, 2, 3), 1042, 222)
    # Actual arrivals at the difference, ReLU and two output gates are 215, 253, 292.
    # A single curved move keeps all three layers in the same left-to-right sweep.
    close = ease(t, 6.15, 7.27) - ease(t, 9.72, 10.98)
    travel = slide(t, 6.8, 10.34)
    z = 1 + 1.42 * (1 - ease(t, -0.07, 1.05)) + close * (1.52 - 0.89 * ease(t, 7.59, 9.35))
    fx = lrp(640, 366 + 613 * travel, close)
    fy = lrp(282, 318 - 20 * sin(pi * travel) - 13 * travel, close)
    return game(p, 2, t * 30, z, fx, fy)


def reuse(p, t):
    x = slide(t, 1.11, 1.945)
    tilt = ease(t, 0.91, 2.06)
    follow = ease(t, 2.8, 5.76)
    # Counter the native pickup enlargement with a short optical pullback.
    lift = ease(t, 1.035, 1.39) - ease(t, 1.37, 1.86)
    z = 4.86 - 3.86 * tilt + 0.59 * follow - 1.04 * lift
    return game(
        p,
        3,
        t * 30,
        z,
        521 - 95 * x - 107 * follow + 18 * bump(t, 1.14, 0.875),
        658 - 281 * x - 30 * sin(pi * x) - 55 * lift,
    )
