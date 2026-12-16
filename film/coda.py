"""A four-case truth table is also the four dots in the approved 07 Trace drawing."""

import re
import xml.etree.ElementTree as ET
from functools import lru_cache
from math import cos, pi, sin

import skia as sk
from ink import (
    INK,
    LOGO,
    PAPER,
    RED,
    WARM,
    bump,
    ease,
    lrp,
    mix,
    out,
    path,
    pop,
    ramp,
    slide,
    svg,
)


def title_xor(p, t):
    """Lift the two inputs from their sockets. Punch the O from their intersection."""
    # Centres in the final camera move.
    pads = [(152.64, 247.22), (152.64, 919.97)]
    entry = -0.705
    if t <= entry:
        return
    gather = ease(t, entry + 0.065, 0.064)
    size = 514
    gap = 360
    offset = lrp(gap, 179, ease(t, 0.105, 0.55))
    radius = lrp(290, 340, ease(t, 0.055, 0.45))
    settle = ease(t, 0.706, 1.075)
    centers = []
    for j in (0, 1):
        goal = (p.cx + (2 * j - 1) * offset, p.cy)
        point = mix(pads[j], goal, gather)
        centers.append(point)
    if t < 0.04:
        spread = ease(t, entry, 0.022)
        for point in centers:
            p.disc(*point, 1380 * spread, PAPER)
    else:
        p.fill(PAPER)

    # Once the two discs touch, the unprinted lens narrows into the counter.
    if t < 1.1:
        for j, (x, y) in enumerate(centers):
            r = lrp(73, radius, gather)
            with p.tr():
                if t < entry + 0.19:
                    p.c.clipPath(sk.Path().addCircle(x, y, r * ease(t, entry, entry + 0.18)), True)
                p.disc(x, y, r + 830 * settle, INK if not j and t < 0.345 else RED)
                if not j and t < 0.345:
                    p.disc(x, y, r * ease(t, 0.054, 0.34), RED)
                if t < 0.367:
                    h = 1 - ease(t, 0.105, 0.365)
                    p.glyph(str(j), x, y, lrp(1.04, 1.12, gather) * r * h, PAPER, 18)
    else:
        p.fill(RED)
    if t >= 0.10:
        scale = 1 + 0.108 * bump(t, 1.01, 0.59)
        cut = lrp(offset, 0, settle)
        rad = lrp(radius, size * 0.492 * scale, settle)
        a, b = [sk.Path().addCircle(p.cx + s * cut, p.cy, rad) for s in (-1, 1)]
        p.shape(sk.Op(a, b, sk.PathOp.kIntersect_PathOp), PAPER)
        p.disc(p.cx, p.cy, 0.306 * size * scale * pop(t, 0.807, 1.075, 1.15), RED)
        for j, ch in enumerate("XR"):
            reveal = pop(t, 0.795 + 0.087 * j, 1.235 + 0.08 * j, 1.29)
            step = (2 * j - 1) * 517
            x, y = (p.cx + step, p.cy)
            p.glyph(ch, x, y, size * reveal, PAPER, 19)
    # Use the open counter for the hand-off to the dark truth table.
    b = ease(t, 1.692, 2)
    if b > 0:
        p.disc(p.cx, p.cy, 1120 * b, INK)
        p.glyph("⊕", p.cx, p.cy, 350 * ease(t, 1.703, 1.988), WARM)


def table(p, t):
    p.fill(INK)
    # Each input changes on a ratchet, the XOR 'on' cells leave orange ink.
    index = min(3, int(t))
    frac = t - index
    # Let the two rollers settle a few frames before their output stamp.
    dial = min(3, int(t + 0.193))
    roll = ease(t, dial - 0.193, dial + 0.058)
    dx, dy = (314, 346)
    match = slide(t, 3.38, 4)
    seat = ease(t, 0, 0.41)
    x0, y0 = lrp(p.cx, 523, seat), p.cy
    mx, my = 1431, 540
    step = 319
    r = 134
    start = ease(t, 0.03, 0.408)
    exit = ease(t, 3.46, 3.94)
    with p.tr(x0, y0, 1 - exit):
        for j in (0, 1):
            old = ((dial - 1) // 2, (dial - 1) % 2)[j]
            now = (dial // 2, dial % 2)[j]
            x = (-1 if j == 0 else 1) * step
            rot = roll if dial and old != now else 1
            with p.tr(x * lrp(0.687, 1, start), 0, start):
                p.c.clipRect(sk.Rect.MakeXYWH(-142, -151, 284, 302), True)
                if rot < 1:
                    p.glyph(str(old), 0, -rot * 350, 268, PAPER, 17)
                p.glyph(str(now), 0, (1 - rot) * 350, 268, PAPER, 17)
        pulse = 1 + 0.12 * bump(frac, 0) if index else 1
        p.glyph("⊕", 0, 0, lrp(350, 194, seat) * pulse, WARM)
    mx, my = mix((mx, my), (p.cx, p.cy), match)
    for j in range(4):
        k = t - j
        x = mx + ((j % 2) - 0.5) * dx
        y = my + (j // 2 - 0.5) * dy
        x0, y0 = bit_pos(p, j)
        x, y = mix((x, y), (x0, y0), match)
        size = lrp(r, 123, match)
        if k < 0:
            p.disc(x, y, 7, 0xFF898C82)
            continue
        lit = j in (1, 2)
        wall = pop(k, 0.045, 0.59, 1.35)
        beat = 1 + 0.06 * bump(k, 0.52, 0.46)
        sr = size * wall * beat
        p.bit(x, y, sr, lit, PAPER, RED)
        if sr > 0:
            ss = sr * 0.975 * (1 - ease(k, 0.755, 1.055)) * (1 - match)
            if j in (1, 2):
                p.glyph("1", x, y, ss, PAPER, 17)
        if 0.22 < k < 0.84:
            z = ramp(k, 0.22, 0.84)
            p.disc(x, y, sr * (1.03 + 0.32 * out(z)), RED if lit else PAPER, 6.5 * (1 - z))


def bit_pos(p, j):
    return p.cx + (j % 2 - 0.5) * 315, p.cy + (j // 2 - 0.5) * 315


def invert_ring(p, x, y, r, iris_radius):
    # Expose the paper through a moving mask, reversing the ink where it passes the ring.
    p.bit(x, y, r, False, PAPER, ratio=4 / 11)
    with p.tr():
        p.c.clipPath(sk.Path().addCircle(p.cx, p.cy, iris_radius), True)
        p.disc(x, y, r, PAPER)
        p.bit(x, y, r, False, INK, ratio=4 / 11)


def orbit(p, t):
    p.fill(INK)
    # One turn, then four impressions in truth-table order. The inside pair need not cross.
    angle = ease(t, 0.04, 1.64)
    r = 123 * (1 + 0.17 * bump(t, 0, 0.7) + 0.124 * bump(t, 1.53, 0.6))
    fall = ease(t, 3.24, 3.947)
    iris = 1120 * fall
    if iris > 0:
        p.disc(p.cx, p.cy, iris, PAPER)
    if t < 1.733:
        for i in range(10, 0, -1):
            a = ease(t - i * 0.049, 0.04, 1.64)
            trail = abs(angle - a)
            if trail < 0.009:
                continue
            reach = 315 + 291 * sin(pi * a) ** 2
            for j in range(4):
                px = (j % 2 - 0.5) * reach
                py = (j // 2 - 0.5) * reach
                x = p.cx + px * cos(a * pi) - py * sin(a * pi)
                y = p.cy + py * cos(a * pi) + px * sin(a * pi)
                p.disc(
                    x,
                    y,
                    104 - i * 6,
                    RED if j in (1, 2) else PAPER,
                    6 * slide(trail, 0.009, 0.047) * (1 - ease(t, 1.37, 1.69)),
                )

    for j in range(4):
        hot = j in (1, 2)
        reach = 315 + 291 * sin(pi * angle) ** 2
        px = (0.5 - j % 2) * reach
        py = (0.5 - j // 2) * reach
        x = p.cx + px * cos(angle * pi) - py * sin(angle * pi)
        y = p.cy + py * cos(angle * pi) + px * sin(angle * pi)
        index = (0, 2, 1, 3)[j]
        spread = ease(t, 1.46 + 0.105 * hot, 2.14 + 0.17 * hot)
        gather = ease(t, 2.985 + 0.09 * (not hot), 3.79)
        x = lrp(x, p.cx + (index - 1.5) * 425, spread - gather)
        line = ease(t, 1.545 + 0.11 * hot, 2.205 + 0.11 * hot) - ease(t, 2.926 + 0.078 * (not hot), 3.50)
        y = lrp(y, p.cy, line)
        tap = 2.14 + index * 0.153
        size = r * (1 + 0.085 * line + 0.127 * bump(t, tap, 0.48))
        if not hot and iris > 0:
            invert_ring(p, x, y, size, iris)
        else:
            if not hot:
                p.disc(x, y, size, INK)
            p.bit(x, y, size, hot, PAPER, RED, 4 / 11)
        if hot:
            reveal = pop(t, tap - 0.053, tap + 0.262, 1.06) * (1 - ease(t, 2.98, 3.28))
            p.glyph("1", x, y, 1.015 * size * reveal, PAPER, 18)
        if tap < t < tap + 0.45:
            tick = ramp(t, tap, tap + 0.45)
            p.disc(x, y, size * (1.07 + 0.29 * out(tick)), RED if hot else PAPER, 7 * (1 - tick))


@lru_cache(None)
def mark_segments():
    xml = ET.parse(LOGO)
    spec = next(g for g in xml.iter() if g.get("stroke-width") == "19")[0].get("d")
    return [path(d) for d in re.findall(r"M[^M]+", spec)]


def logo(p, t):
    # All 24 strokes use the actual wordmark's paths and square stroke ends.
    p.fill(PAPER)
    v = p.v
    w = 1.22 if v else 1.65
    beat = ease(t, 0, 0.94 if not v else 0.96)
    leave = ease(t, 7.29, 8.00)
    unit = beat * (1 - leave)
    clock = t * 1.19
    upper = 1 - ease(t, 7.00, 7.46)
    lower = 1 - ease(t, 7.09, 7.55)
    if clock > 0.60 and lower > 0.003:
        with p.tr(p.cx - w * 327.5, p.cy - w * 166, w):
            stamp(p, clock, upper, lower)
    for j in range(4):
        origin = bit_pos(p, j)
        x, y = mix(
            origin,
            (p.cx + w * (216 + (j % 2) * 231 - 327.5), p.cy + w * (101 + (j // 2) * 128 - 166)),
            unit,
        )
        hot = j in [1, 2]
        size = lrp(123, (12 if hot else 11) * w, unit)
        size *= 1 + 0.26 * bump(t, 0.96 + j * 0.27, 0.64) + 0.24 * bump(t, 4.0, 0.87)
        p.bit(x, y, size, hot, INK, RED, 4 / 11)


def stamp(p, clock, upper, lower):
    # Pressure releases on two baselines, leaving the four pins in the paper.
    starts = [
        2.25,
        2.00,
        1.76,
        1.56,
        0.91,
        1.21,
        1.36,
        1.48,
        1.69,
        1.77,
        0.79,
        1.22,
        1.37,
        1.67,
        1.87,
        1.60,
        1.06,
        1.3,
        1.46,
        1.68,
        1.50,
        1.12,
        1.55,
        1.80,
    ]
    times = [
        0.49,
        0.44,
        0.52,
        0.61,
        0.46,
        0.51,
        0.53,
        0.51,
        0.39,
        0.49,
        0.48,
        0.51,
        0.55,
        0.7,
        0.61,
        0.86,
        0.48,
        0.53,
        0.48,
        0.64,
        0.53,
        0.47,
        1.08,
        0.40,
    ]
    for i, curve in enumerate(mark_segments()):
        shrink, cy = (upper, 101) if i < 15 else (lower, 229)
        if shrink < 0.004:
            continue
        with p.tr(10, cy + (10 - cy) * shrink, 1, sy=shrink):
            length = ease(clock, starts[i], starts[i] + times[i])
            if i in (1, 3, 8, 11, 15, 19):
                p.stroke(curve, 19, INK, 1, 1 - length)
            else:
                p.stroke(curve, 19, INK, length)
    if upper < 0.004:
        return
    with p.tr(0, 101 * (1 - upper), 1, sy=upper):
        the = pop(clock, 2.28, 2.97, 1.25)
        if the > 0:
            with p.tr(0, 61 * (1 - the), 1, sy=the):
                svg("The").render(p.c)
        demo = (
            "M5 4.5H15 Q35 4.5 35 25T15 45.5H5Z",
            "M79 4.5H52V45.5H79 M52 24H76",
            "M94 50V5H96L111 30L126 5H128V50",
            "M161 4.5 C170 4.5 177 11.5 177 20.5 V29.5 C177 38.5 170 45.5 161 45.5 C152 45.5 145 38.5 145 29.5 V20.5 C145 11.5 152 4.5 161 4.5Z",
        )
        for i, c in enumerate(demo):
            f = pop(clock, 2.96 + 0.15 * i, 3.52 + 0.15 * i, 1.53)
            if f <= 0:
                continue
            with p.tr(462, 10 + 50 * (1 - f), 1, sy=f):
                p.stroke(c, 9, RED, square=True)
