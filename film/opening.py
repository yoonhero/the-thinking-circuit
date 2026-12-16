"""The four i-dots on the trace lettering act as a little four-pad drum machine."""

from math import pi, sin

import skia as sk
from ink import INK, PAPER, RED, bump, ease, lrp, mix, out, pop


def ripple(p, x, y, r, c, v):
    if 0 < v < 1:
        p.disc(x, y, r * (1.1 + 0.29 * out(v)), c, 8 * (1 - v) + 1)
        if v < 0.7:
            p.disc(x, y, r * (1.04 + 0.22 * out(v / 0.7)), c, 3 * (1 - v / 0.7))


def tape(p, b):
    p.fill(PAPER)
    spread = ease(b, 0.64, 2.23)
    pitch = 315 - 132 * spread
    swing = ease(b, 0.72, 1.54) + ease(b, 1.62, 2.68)
    land = ease(b, 2.8, 4)
    # The two long strokes left by an active hole become the contacts of the minus part.
    for j in range(-6, 6):
        for i in range(-6, 6):
            lead = (i == -1 or i == 0) and j == -1
            distance = max(abs(j + 0.5), abs(i + 0.5)) - 0.5
            x = p.cx + (i + 0.5) * pitch
            y = p.cy + (j + 0.5) * pitch
            phase = b - distance * 0.14 - 0.049 * (i + j)
            impulse = phase % 1.5
            if distance:
                grow = pop(phase, 0.64, 1.49, 1.1)
            else:
                grow = 1.0
            hot = (i + j) % 2 == 1
            hit = 0 if j == -1 else 0.75
            r = (123 - 67 * spread) * (1 + 0.20 * bump(b, hit, 0.70))
            rad = r * grow
            if not lead:
                rad *= 1 - ease(b, 2.36 + abs(j + 0.5) * 0.069, 3.42 + abs(j + 0.5) * 0.085)
            dx = pitch * (swing - 2 * ease(b, 2.66, 3.58)) * (-1 if j % 2 == 0 else 1)
            x += dx
            if lead:
                target = operands(p, i + 1, 0)
                x, y = mix((x, y), target, land)
                rad = lrp(rad, 219, land)
            if rad <= 0.02:
                continue
            if x < -rad * 2 or x > p.w + 2 * rad or y < -2 * rad or y > p.h + 2 * rad:
                continue
            kick = sin(pi * ease(impulse, 0, 0.8)) if impulse <= 0.8 else 0
            stretch = kick * spread * (1 - land)
            if hot:
                extent = rad * (1.03 * stretch)
                p.rect(x - rad - extent, y - rad, 2 * (rad + extent), rad * 2, RED, rad)
            else:
                p.bit(x, y, rad, False, ratio=lrp(0.36, 0.125, land if lead else 0))
            if not distance and hot and b < 1.6:
                ripple(p, x, y, rad, RED, (b - hit) / 0.71)
            if 2.13 < b < 3.4 and not lead and hot:
                if (i + j) % 4 == 1:
                    p.disc(x, y, rad * 0.5 * ease(b, 2.15, 2.75), PAPER)
    if b >= 3.38:
        r = 219
        for j in (0, 1):
            x, y = operands(p, j, 0)
            n = pop(b, 3.64 + j * 0.29, 4.31 + j * 0.32)
            p.glyph("13"[j], x, y, r * 1.04 * n, INK if j == 0 else PAPER)


def operands(p, i, k):
    return mix((518 + i * 884, 540), (231 + i * 635, 540), k)


def minus(p, x, y, w, scale, ink, neg):
    if w < 0.1:
        return
    a = scale * 26
    p.rect(x - w / 2, y - a / 2, w, a, ink, scale * 5)
    if w > 38 * scale:
        for s in (-1, 1):
            for dx in (7, 10):
                xx = x + s * (w * 0.5 - dx * scale)
                p.line((xx, y - 4 * scale), (xx, y + 4 * scale), 1.1 * scale, neg)


def equation(p, b):
    p.fill(PAPER)
    k = ease(b, 5.31, 6.19)
    center = mix((p.cx, p.cy), (548.5, 540), k)
    r = lrp(219, 164, k)
    unfold = pop(b, 4.48, 5.3, 1.42)
    for j in [0, 1]:
        x, y = operands(p, j, k)
        rr = r * (1 + 0.065 * bump(b, 4 + j * 0.25, 0.54))
        p.bit(x, y, rr, j == 1, ratio=0.125)
        n = pop(b, 3.64 + j * 0.29, 4.31 + j * 0.32)
        p.glyph("13"[j], x, y, rr * 1.04 * n, INK if not j else PAPER)
    size = lrp(3.08, 1.96, k)
    minus(p, *center, 95 * size * unfold, size, INK, PAPER)
    if 4.57 < b < 5.55:
        ext = ease(b, 4.57, 4.95) * (1 - ease(b, 5, 5.55))
        for side in [-1, 1]:
            half = 95 * size * 0.5 * unfold
            x = p.cx + side * half
            gap = max(0, 442 - r - half)
            if gap > 5:
                p.line((x, p.cy), (x + side * gap * ext, p.cy), 6, INK)
                p.disc(x + side * gap * ext, p.cy, 10 * ext, INK)
    ex, ey = (1174, 540)
    for j in [-1, 1]:
        w = 158 * pop(b, 5.97 + j * 0.065, 6.42 + j * 0.07)
        p.rect(ex - w / 2, ey + j * 30 - 13, w, 26, INK, 2)
    x, y = (1576, 540)
    bracket = pop(b, 6.04, 6.75, 1.38)
    r = 1.0
    if bracket > 0:
        with p.tr(x, y, bracket * r):
            p.brackets(0, 0, 456, 316, 13, RED, 47)
    minus_pos = x - 105 * r
    for i, s in enumerate("−2"):
        f = pop(b, 6.27 + i * 0.172, 6.92 + i * 0.17, 1.99)
        p.glyph(s, minus_pos + i * 205 * r, y, 205 * r * f, RED)
    if b > 7:
        cut = ease(b, 7.21, 7.98)
        x, y = mix((minus_pos, y), (p.cx, p.cy), cut)
        w = 140 * r + p.w * 2 * cut
        hh = 37 * r + (p.h - 37 * r) * ease(b, 7.50, 7.97)
        p.rect(x - w / 2, y - hh / 2, w, hh, RED)
        if b > 7.66:
            span = 708 * ease(b, 7.67, 8.0)
            minus(p, p.cx, p.cy, span, 6.82, PAPER, RED)


def slit(p, b):
    if b >= 0.83:
        return
    # Match the aperture to the photographed minus bar.
    yy = p.cy
    w = 708 + (p.w - 708) * ease(b, 0, 0.6)
    h = 174 + (p.h - 174) * ease(b, 0.02, 0.83)
    aperture = sk.Path()
    aperture.addRect(sk.Rect.MakeWH(p.w, p.h))
    r = 33 * (1 - ease(b, 0, 0.5))
    aperture.addRoundRect(sk.Rect.MakeXYWH(p.cx - w / 2, yy - h / 2, w, h), r, r)
    aperture.setFillType(sk.PathFillType.kEvenOdd)
    p.shape(aperture, RED)
