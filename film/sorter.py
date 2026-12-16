"""A mechanical reduction: two differences, a rectifier and a sum become one reusable chip."""

from math import pi, sin

import skia as sk
from ink import (
    BLACK,
    INK,
    PAPER,
    RED,
    TEAL,
    bump,
    ease,
    linepath,
    lrp,
    mix,
    out,
    path,
    pop,
    ramp,
)
from plates import sort

TYPES = ("sub", "relu", "sub", "add")
# 2-2, 1280 x 720. Points are the input, output and operator centres in shot 02.
BOARD = [
    (64, 172),
    (64, 512.2),
    (1216, 172),
    (1216, 415),
    (332.8, 323.2),
    (640, 258.4),
    (947.692, 174.769),
    (947.2, 415),
]
PRINT = [(91, 157), (91, 563), (1189, 157), (1189, 563), (329, 360), (624, 360), (928, 202), (928, 492)]


def trace(p, points, level, t, w):
    start = [0.06, 0.82, 1.54, 2.41][level]
    route = linepath(points)
    p.stroke(route, w, BLACK)
    if t >= start and t < start + 1.04:
        p.trail(route, ramp(t, start, start + 1) * 1.32, RED, w + 3, 0.38, 11)


def scheme(p, t, zoom):
    k = ease(t, 0.32, 1.18)
    points = [mix(src, dst, k) for src, dst in zip(BOARD, PRINT)]
    base = 1.7230769
    radius = lrp(30, 63, k)
    w = lrp(3.9, 5.4, k)
    # Socket centres land on the exact pin positions of the saved component.
    lock = ease(t, 3.32, 4.64)
    vanish = 1 - ease(t, 3.58, 4.19)
    pin = 5.55 / zoom
    a, b, lo, hi, *cells = points
    a, b, lo, hi = [
        mix(pos, (640 + sx * 98 * pin, 360 + sy * 18 * pin), lock)
        for pos, (sx, sy) in zip(points[:4], [(-1, -1), (-1, 1), (1, -1), (1, 1)])
    ]
    nscale = [base * (1 + 0.125 * bump(t, start, 0.62)) for start in (0.8, 1.52, 2.27, 2.27)]

    def inputs(i, sign):
        return cells[i][0] - nscale[i] * 62, cells[i][1] + nscale[i] * 16 * sign

    def source(i):
        return cells[i][0] + nscale[i] * 62, cells[i][1]

    def wire(q, layer, bridge=False):
        if bridge:
            p.stroke(linepath(q), w + 19, PAPER, 0.985, 0.015)
        trace(p, q, layer, t, w)

    side = lrp(lrp(145, 187, k), a[0] + 19 * pin, lock)
    ua, ub = (side, a[1]), (side, b[1])
    wire([a, ua, (inputs(0, -1)[0] - 25, inputs(0, -1)[1]), inputs(0, -1)], 0)
    wire([b, ub, (inputs(0, 1)[0] - 25, inputs(0, 1)[1]), inputs(0, 1)], 0)
    wire([ua, inputs(2, -1)], 0)
    wire([ub, inputs(3, 1)], 0)
    for x, y in (ua, ub):
        p.disc(x, y, 6.1 * vanish, BLACK)
    wire(
        [
            source(0),
            (source(0)[0] + 27, cells[0][1]),
            (inputs(1, 0)[0] - 26, cells[1][1]),
            inputs(1, 0),
        ],
        1,
    )
    q = (source(1)[0] + 27, cells[1][1])
    wire([source(1), q, (inputs(2, 1)[0] - 22, inputs(2, 1)[1]), inputs(2, 1)], 2)
    wire([q, (inputs(3, -1)[0] - 22, inputs(3, -1)[1]), inputs(3, -1)], 2)
    p.disc(*q, 6.1, BLACK)
    for i, end in enumerate((lo, hi)):
        wire([source(2 + i), (end[0] - 19 * pin * lock, end[1]), end], 3)
    if lock:
        for i, (x, y) in enumerate([a, b, lo, hi]):
            stem = side - a[0] if i < 2 else -19 * pin * lock
            p.line((x, y), (x + stem, y), lrp(w, 2.9 * pin, lock), BLACK)
            with p.tr(x, y, pin * (1 - vanish)):
                p.pin(0, 0, i >= 2)
    if vanish:
        for i, (x, y) in enumerate((a, b, lo, hi)):
            r = radius * vanish
            num = "3113"[i]
            if i < 2:
                p.disc(x, y, r, PAPER)
                p.disc(x, y, r, INK, w)
                p.glyph(num, x, y, r * 0.99, INK)
            else:
                hit = bump(t, 3.13, 0.63)
                p.rect(x - r * 0.97, y - 1.25 * r, r * 2, 2.5 * r, PAPER)
                p.brackets(x, y, 1.84 * r, 2.29 * r, w, TEAL, 0.285 * r)
                p.glyph(num, x, y, r * 1.02 * (1 + 0.14 * hit), TEAL)
    for i, (x, y) in enumerate(cells):
        p.gate(TYPES[i], x, y, nscale[i])


def lid(p, t, thin=False):
    # Drawn in the same 164 × 76 space as chip.svg. The two terminals sit 36 units apart.
    body = "M-82 -38H68L82 -24V38H-82Z"
    edge = "M-77 -33H65L77 -21V33H-77Z"
    label = pop(t, 5.59, 6.36, 2.25)
    c = BLACK
    if thin:
        p.stroke(body, 1.32, INK)
        return
    for j in (-1, 1):
        for side in (-1, 1):
            d = float(t >= 5.39)
            y = j * 18
            if d > 0.002:
                p.line((side * 79, y), (side * (79 + 19 * d), y), 2.9, c)
                with p.tr(side * (79 + 19 * d), y, d):
                    p.pin(0, 0, side == 1)
    close = ease(t, 4.40, 5.29)
    if close <= 0:
        return
    with p.tr():
        p.c.clipPath(path(body), True)
        p.rect(-83, -39, 166, 40 * close, c)
        p.rect(-83, 39 - 40 * close, 166, 40 * close, c)
        if t > 5.22:
            p.stroke(edge, 0.74, 0xFF62635F, trim=out(t, 5.22, 6.09))
            # The connections pressed into the lid mirror the actual sorter.
            with p.tr(-49, -26, 0.076):
                for i, points in enumerate(
                    (
                        [(-450, 130), (328, 130), (721, 130), (813, 176)],
                        [(-450, 573), (156, 573), (286, 428)],
                        [(-450, 130), (160, 130), (214, 341)],
                        [(411, 371), (524, 366), (590, 241), (706, 241), (811, 220)],
                        [(706, 241), (813, 478)],
                        [(117, 573), (811, 543)],
                        [(1015, 202), (1190, 202), (1450, 128), (1730, 128)],
                        [(1015, 509), (1250, 509), (1450, 573), (1730, 573)],
                    )
                ):
                    p.stroke(linepath(points), 6, 0xFF484948, out(t, 5.23 + i * 0.035, 6.11 + i * 0.076))
                for x, y in [(323, 375), (646, 243), (914, 203), (914, 503)]:
                    with p.tr(x, y, out(t, 5.33, 6.19)):
                        p.stroke("M-100 -32H100V32H-100Z", 6, 0xFF5C5C57)
    if label > 0:
        # Slide the lettering onto the existing tray label during the fold.
        hand = ease(t, 7.26, 7.995)
        size = label * (lrp(1, 1.42, hand) - 0.44 * sin(pi * hand) ** 2)
        # Print in reverse on the chip only. The lettering exits between the two sockets.
        for inside in (True, False):
            with p.tr():
                p.c.clipPath(path(body), sk.ClipOp.kIntersect if inside else sk.ClipOp.kDifference, True)
                with p.tr(168 * hand, 1 * (1 - hand), size):
                    if inside:
                        p.rect(-33, -11, 66, 22, BLACK)
                    p.text("Sorter", 0, -0.6, 19, PAPER if inside else INK, 4 if inside else 1)


def fold(p, t):
    if t < 0.58:
        sort(p, 11.999)
    else:
        p.fill(PAPER)
    spread = ease(t, 2.8, 3.52)
    shrink = ease(t, 3.31, 4.64)
    if t < 5.39:
        with p.tr():
            if t < 0.58:
                xx = ease(t, -0.08, 0.58) * 2400 - 400
                shape = linepath([(0, 0), (xx, 0), (xx + 368, 1080), (0, 1080)])
                shape.close()
                p.c.clipPath(shape, True)
                p.fill(PAPER)
            z = 1.5 + 0.055 * spread - 0.84 * shrink
            with p.tr(p.cx, p.cy, z):
                with p.tr(-640, -360):
                    scheme(p, t, z)
    if t < 4.03:
        return
    # A stack of offset prints releases into the actual tray.
    # The outlines ratchet at 30 Hz, the actual part keeps moving at 60.
    tick = round(t * 15) / 15
    gaps = [
        ease(tick, 6.08 + i * 0.13, 6.86 + i * 0.09) - ease(tick, 7.39 - i * 0.054, 7.95 - i * 0.078)
        for i in range(5)
    ]
    scale = 5.55
    scale *= 1 + 0.10 * bump(t, 5.39, 0.71)
    x, y = p.cx, p.cy
    rot = 0
    squeeze = ease(t, 6.98, 8.0)
    x, y = mix((x, y), (963, 642.6), squeeze)
    scale = lrp(scale, 3.05, squeeze)
    rot = -4.3 * sin(pi * squeeze)
    for j in [-1, 1]:
        if sum(gaps) > 0.01:
            for i in range(5, 0, -1):
                shift = j * sum(gaps[:i])
                xx = x + 39 * shift
                yy = y + 55 * shift
                with p.tr(xx, yy, scale, rot):
                    p.shape("M-82 -38 H68 L82 -24 V38 H-82Z", PAPER)
                    lid(p, t, True)
    with p.tr(x, y, scale, rot):
        lid(p, t)
