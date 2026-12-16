"""One playable thought for a vertical frame. Input 1 leads to the left pin until the swap."""

from math import cos, pi, sin

import skia as sk
from coda import bit_pos, logo
from ink import (
    BLACK,
    INK,
    PAPER,
    RED,
    TEAL,
    WARM,
    bump,
    ease,
    linepath,
    lrp,
    mix,
    out,
    pop,
    ramp,
    slide,
    tint,
)

X = 514
PAD = [X - 223, X + 223]
TOP = 526
GATE = 1016
PIN = GATE - 102
BASE = 1400
CROSS = "M0 0V98L24 76L41 114L60 105L42 68H76Z"


def contact(p, x, y, t, col, r):
    if 0 < t < 0.66:
        k = ramp(t, 0, 0.66)
        p.disc(x, y, r * (0.77 + 0.73 * out(k)), col, 10 * (1 - k))


def tip(p, t):
    if not 4.86 < t < 9.21:
        return
    fade = pop(t, 4.86, 5.24, 1) * (1 - ease(t, 8.66, 9.21))
    u = slide(t, 4.86, 5.91)
    press = bump(t, 6, 0.56)
    release = bump(t, 8, 0.56)
    x, y = endpoints(t)[1]
    x -= 112 * (1 - u) - 96 * ease(t, 8.16, 9.21)
    y += 128 * (1 - u) + 127 * ease(t, 8.16, 9.21)
    with p.tr(x + 6, y + 9, fade * (1 - 0.21 * press + 0.14 * release), -5 + 4 * release):
        p.stroke(CROSS, 14, PAPER)
        p.shape(CROSS, INK)


def endpoints(t):
    # Touch the occupied pin, pull the plug clear, and let its neighbour spring into place.
    q = slide(t, 6.11, 7.935)
    k = ease(t, 7.42, 8.065)
    return [
        (lrp(PAD[1], PAD[0], k) - 23 * bump(t, 8.051, 0.52), PIN - 46 * sin(pi * k)),
        (lrp(PAD[0], PAD[1], q), PIN - 150 * sin(q * pi) ** 0.72),
    ]


def leads(p, t, show):
    ends = endpoints(t)
    for j in [0, 1]:
        left = PAD[j]
        x, y = ends[j]
        start = (left, TOP + 114)
        route = sk.Path().moveTo(*start)
        route.cubicTo(left, TOP + 230, x, y - 111, x, y)
        active = j == 1 and 6 < t < 8
        weight = 14.5 if active else 12
        p.stroke(route, weight + 29, PAPER, show, cap=True)
        p.stroke(route, weight, RED if active else INK, show, cap=True)
        for start, stop, c in [(1 + 0.25 * (1 - j), 2.19, RED), (8.78 + j * 0.26, 10.11, TEAL)]:
            u = (t - start) / (stop - start)
            if 0 < u < 1.34:
                p.trail(route, u, c, 17, 0.32, 26)
        if active:
            p.disc(x, y, 32, RED)
            p.disc(x, y, 13, PAPER)
        if j == 0 and 7.42 < t < 8.04:
            p.disc(x, y, 19, INK)
    # The player keeps the same two sockets; only the leads move.
    for j, x in enumerate(PAD):
        focus = (
            slide(t, 5.5, 6.06) - slide(t, 6.23, 6.59)
            if j == 0
            else slide(t, 7.26, 7.67) - slide(t, 8.01, 8.33)
        )
        if focus > 0:
            p.disc(x, PIN, 46 * focus, RED, 7)
        contact(p, x, PIN, t - 8.0 - 0.052 * (1 - j), TEAL, 57)


def operator(p, t, k):
    hit = bump(t, 2.21) + bump(t, 10.136)
    wall = 1 + 0.035 * hit + 0.032 * bump(t, 8)
    with p.tr(X, GATE, wall * k, sy=k * (1 - 0.037 * hit)):
        p.line((0, 62), (0, 99), 18, BLACK)
        for x in [-223, 223]:
            p.line((x, -102), (x, -76), 18, BLACK)
        p.rect(-353, -81, 706, 162, BLACK, 28)
        p.rect(-337, -65, 674, 130, 0xFF54565C, 14)
        p.rect(-332, -60, 664, 120, BLACK, 9)
        for s in [-1, 1]:
            for span in [280, 295]:
                p.rect(-2 + s * span, -31, 5, 62, PAPER, 1)
        with p.tr(0, 102, 4.28):
            p.pin(0, 0, True)
        # Place operands inside the part so the crossing has a readable consequence.
        start = pop(t, 1.816, 2.316, 1.25)
        for j in range(2):
            roll = ease(t, 7.615 + 0.095 * j, 8.103 + 0.095 * j)
            s = 2 * j - 1
            with p.tr(123 * s, 0):
                p.c.clipRect(sk.Rect.MakeXYWH(-49, -51, 98, 102), True)
                p.glyph("13"[j], 0, s * 116 * roll, 85 * start, PAPER)
                p.glyph("31"[j], 0, s * 116 * (roll - 1), 85 * start, PAPER)
        p.rect(-39, -7, 78, 14, PAPER)


def punch(p, t):
    # A small burst of the same paper strips and holes as the game. Step on twos.
    if not 0 < t < 2.63:
        return
    t = round(15 * t) / 15
    for j in range(28):
        u = t - ((j * 3) % 7) * 0.034
        if u <= 0:
            continue
        age = ramp(u, 0, 2.42 - (j % 4) * 0.19)
        sz = (1 - ease(age, 0.56, 1)) * out(u, 0, 0.082)
        if sz < 0.005:
            continue
        side = (-1) ** j
        x = X + side * (90 + (156 + j * 61 % 167) * (1 - (1 - age) ** 3) + 11 * sin(14 * age + j))
        y = BASE - 24 - (799 + (j * 139) % 750) * age + 1376 * age**2
        color = [WARM, INK, TEAL, TEAL][j % 4]
        with p.tr(x, y, sz, j * 39 + age * (640 - 110 * (j % 3))):
            if j % 5 == 1:
                p.bit(0, 0, 10, j % 2, INK, RED)
            else:
                p.rect(-4, -16, 9, 22 + 10 * cos(age * 18 + j), color, 2)


def output(p, t, k):
    y = BASE
    q = slide(t, 6, 6.45)
    status = ease(t, 2.94, 3.13) - q
    passed = ease(t, 11.83, 12.02)
    ink = tint(tint(INK, RED, status), TEAL, passed)
    line = linepath([(X, GATE + 95), (X, BASE - 141)])
    p.stroke(line, 12, INK, k)
    for a, b, c in [(2.22, 3, RED), (10.19, 11.9, TEAL)]:
        u = (t - a) / (b - a)
        if 0 < u < 1.55:
            p.trail(line, u, c, 16, 0.54, 26)
    with p.tr(X, BASE - 140, 4.11 * k):
        p.pin(0, 0, False)
    punch(p, t - 12)
    hit = bump(t, 3, 0.6)
    yes = bump(t, 12, 0.8)
    with p.tr(X + 18 * hit - 10 * bump(t, 3.16, 0.31), y, k * (1 + 0.065 * hit + 0.09 * yes)):
        w = 364 - 76 * passed
        p.brackets(0, 0, w, 214, 13, ink, 34)
        bad = pop(t, 2.92, 3.32, 1.88) * (1 - q)
        if bad > 0:
            p.glyph("−", -79, 0, 123 * bad, RED)
            p.glyph("2", 72, 0, 146 * bad, RED)
        if 3 < t < 6.4:
            with p.tr(228, -93, pop(t, 3, 3.38) * (1 - q), 45):
                p.glyph("+", 0, 0, 70, RED)
        if t < 2.93 or 6.27 < t < 11.96:
            r = (1 - ease(t, 2.69, 2.93)) + (slide(t, 6.27, 6.77) - slide(t, 11.59, 11.96))
            p.disc(0, 0, 9 * r, INK)
        if t >= 11.89:
            p.glyph("2", 0, 0, 156 * pop(t, 11.89, 12.23), TEAL)
            with p.tr(197, -92, pop(t, 12.06, 12.39, 2.26)):
                p.stroke("M-31 0 L-9 22 L30 -25", 14, TEAL, ease(t, 12.07, 12.43), cap=True)


def teaser(p, t):
    # Start on the crossed leads. The end card unfolds into frame one on repeat.
    t = (t + 1) % 20
    if t >= 15:
        # Keep the full name still long enough for a first reading.
        return logo(p, min((t - 15) * 1.93, 4 + (t - (15 + 4 / 1.93)) * 4 / (5 - 4 / 1.93)))
    p.fill(PAPER)
    expand = ease(t, 0, 0.81) - ease(t, 14.03, 15)
    start = pop(t, 0.285, 0.866, 1.08) * (1 - ease(t, 13.906, 14.537))
    wires = out(t, 0.52, 0.98) * (1 - ease(t, 13.94, 14.34))
    if expand > 0.01:
        for j in range(-7, 8):
            for i in range(6):
                r = 2.65 * (1 - (abs(j) / 9) ** 3) * expand
                p.disc(X + 54 * j, 630 + i * 54, r, 0xFFD7D6C9)
    if start > 0.001:
        if wires > 0:
            leads(p, t, wires)
        output(p, t, start)
        operator(p, t, start)
    for j in range(4):
        upper = j < 2
        x, y = mix(bit_pos(p, j), (PAD[j % 2], TOP if upper else PIN), expand)
        hot = j in [1, 2]
        if upper:
            r = lrp(123, 126, expand)
            r *= 1 + 0.1 * (bump(t, 1 + 0.25 * (1 - j), 0.66) + bump(t, 8.78 + j * 0.26, 0.61))
            p.disc(x, y, r, PAPER)
            p.bit(x, y, r, hot, INK, RED, lrp(4 / 11, 0.105, expand))
            p.glyph("31"[j], x, y, r * 1.08 * start, PAPER if hot else INK)
        else:
            size = 1 - ease(expand, 0.4, 1)
            p.bit(x, y, 123 * size, hot, INK, RED, 4 / 11)
            if size < 0.99:
                with p.tr(x, y, 5.21 * (1 - size) * (1 + 0.13 * bump(t, 8))):
                    p.pin(0, 0, False)
    if start > 0:
        with p.tr(X, 253, start):
            p.text("Make 2.", 0, 0, 112, INK, 6)
    tip(p, t)
