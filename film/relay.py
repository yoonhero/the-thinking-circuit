"""Graphic bridge made from the two equal runs of the game's ReLU."""

import skia as sk
from ink import (
    INK,
    PAPER,
    TEAL,
    WARM,
    at,
    bump,
    ease,
    linepath,
    lrp,
    mix,
    paint,
    ramp,
    sat,
    slide,
)


def launch_point(p):
    return (660, 725)


def token(p, x, y, t, radius, r0):
    # Keep the value on the same piece of paper as it passes through the aperture.
    hit = bump(t, 0, 0.51)
    turn = bump(t, 0.75, 0.61)
    radius *= 1 + 0.13 * hit + 0.08 * turn
    face = ease(t, -0.295, -0.075)
    with p.tr(x, y, 1 + 0.077 * hit - 0.07 * turn, sy=1 - 0.077 * hit + 0.07 * turn):
        p.disc(0, 0, radius + 13, TEAL)
        p.disc(0, 0, radius * face, WARM)
        size = lrp(r0, radius * 1.07, ease(t, -0.5, 0)) * (1 - ease(t, 0.93, 1.49))
        p.glyph("2", 0, 0, size, PAPER)


def seal(p, b):
    if b < -0.59:
        return
    x, y = (1576, 539.4)
    cover = ease(b, -0.59, -0.045)
    if cover <= 0:
        return
    # The crop follows the output, so the 2 stays visible through the cut.
    point = mix((x, y), launch_point(p), slide(b, -0.47, 0))
    center = mix((x, y), (p.cx, p.cy), ease(cover, 0.24, 1))
    with p.tr():
        p.c.clipPath(sk.Path().addCircle(*center, 1260 * cover), True)
        p.fill(TEAL)
        width = 257
        p.line((-50, point[1]), (point[0] + 145, point[1]), width * ease(b, -0.245, 0), PAPER)
        token(p, *point, b, lrp(119, 103, ease(b, -0.41, 0)), 126)


def match(p):
    # Local transform of the actual ReLU path in the next frame, including its offset.
    x, y, z = (960, 454.41, 6.247)
    return (x - 4.544 * z, y), 0.504 * z


def iris(p, b):
    if b >= 0.65:
        return
    (x, y), k = match(p)
    u = ease(b, 0, 0.65)
    distance = 64 * k + 1550 * u
    width = 48 * k + 3200 * u
    # The two strokes open up like an elbow. Clip them as a union, including the outside join.
    with p.tr():
        for to in [(x - distance, y), (x + distance, y - distance)]:
            solid = sk.Path()
            paint(INK, width).getFillPath(linepath([(x, y), to]), solid)
            p.c.clipPath(solid, sk.ClipOp.kDifference, True)
        p.c.clipPath(sk.Path().addCircle(x, y, width / 2), sk.ClipOp.kDifference, True)
        p.fill(TEAL)


def rails(p, t):
    p.fill(TEAL)
    # At this magnification each printed band follows the centre line of the active gate.
    a = ease(t, 0.32, 1.62)
    travel = ease(t, 0.0, 2.8)
    collapse = ease(t, 2.83, 4.0)
    end, k0 = match(p)
    hinge = mix((1094 - travel * 252, 725 + travel * 132), end, collapse)
    large = lrp(257, 57.5, a)
    stroke = lrp(large, 48 * k0, collapse)
    pitch = large * 1.78 + 12
    # Offsets about the bisector give the elbows a constant separation on the diagonal.
    for j in [*range(-12, 0), *range(12, -1, -1)]:
        skew = j * pitch
        x, y = hinge[0] + skew * 0.41421, hinge[1] + skew
        u = ease(t, 0.16 + 0.035 * abs(j), 1.31 + 0.068 * abs(j))
        left = lrp(1700, 64 * k0, collapse)
        right = lrp(2150, 64 * k0, collapse)
        dist = abs(j)
        retract = ease(t, 2.08 + 0.064 * dist, 3.15 + 0.045 * dist)
        part = 1 if not j else 1 - retract
        if part < 0.003 or (j and u <= 0):
            continue
        if j:
            x += retract * 770 * (1 if j > 0 else -1)
        route = linepath([(x - left, y), (x, y), (x + right, y - right)])
        if (j % 4 == 1 and j < 0) or (j % 5 == 0 and j > 0):
            ink = WARM
        else:
            ink = PAPER
        if j:
            phase = t - 1.1 - abs(j) * 0.062
            lw = stroke * part * (1 + 0.079 * bump(phase, 0, 0.5))
            p.stroke(route, lw, ink, u)
            k = ramp(phase, 0.1, 1.78)
            if phase > 0.1 and k < 1:
                u2 = sat(k * 1.38 - 0.09)
                p.stroke(route, lw * 0.49, TEAL, min(u, u2 + 0.124), u2, True)
        else:
            # One pulse runs along the bend. Its two sides become the edge engraving.
            width = stroke * (1 + 0.14 * bump(t, 1.51, 0.65))
            # The ball lands on the horizontal leg, turns on the offbeat and releases the other lines.
            if t < 2.00:
                distance = (launch_point(p)[0] - x) * (1 - ramp(t, 0, 0.75) ** 1.64)
                rise = 1410 * (0.59 * ramp(t, 0.75, 2.0) + 0.41 * ramp(t, 0.75, 2.0) ** 2)
                head = (left + distance + rise + 145 + 945 * ease(t, 0.18, 1.51)) / (left + right * 2**0.5)
                p.stroke(route, width, PAPER, min(1, head))
                radius = lrp(103, 48, a)
                token(p, x + distance + rise / 2**0.5, y - rise / 2**0.5, t, radius, 126)
            else:
                p.stroke(route, width, PAPER)
            if collapse > 0:
                p.stroke(route, 2 * k0 * collapse, TEAL, 0.94, 0.06)
                for q in (0.056, 0.082, 0.93, 0.953):
                    x0, y0 = at(route, q)
                    with p.tr(x0, y0, 1, 0 if q < 0.5 else -45):
                        p.line((0, -6 * k0 * collapse), (0, 6 * k0 * collapse), 1.1 * k0, TEAL)
