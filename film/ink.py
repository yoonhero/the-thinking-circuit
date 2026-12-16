"""Small vector drawing vocabulary shared by both edits. No external font files."""

from contextlib import contextmanager
from functools import lru_cache
from math import exp, pi, sin
from pathlib import Path

import skia as sk
from fontTools.pens.basePen import BasePen
from fontTools.svgLib.path import parse_path

PROJECT = Path(__file__).resolve().parents[1]
ART = PROJECT / "app/art"
LOGO = PROJECT / "docs/design/brand/thinking-circuit/type/07.svg"
PAPER = 0xFFF9F7EF
FIELD = PAPER
INK = 0xFF262722
BLACK = 0xFF141519
RED = 0xFFE24716
TEAL = 0xFF096756
WARM = 0xFFEF5924


def sat(v):
    return max(0.0, min(1.0, v))


def lrp(a, b, k):
    return a + (b - a) * k


def mix(a, b, k):
    return (lrp(a[0], b[0], k), lrp(a[1], b[1], k))


def ramp(t, a, b):
    return sat((t - a) / (b - a))


def ease(t, a=0.0, b=1.0):
    x = ramp(t, a, b)
    return x * x * x * (10 + x * (-15 + 6 * x))


def slide(t, a=0, b=1):
    x = ramp(t, a, b)
    return x * x * (3 - 2 * x)


def out(t, a=0, b=1):
    return 1 - (1 - ramp(t, a, b)) ** 3


def pop(t, a=0, b=1, k=1.8):
    x = ramp(t, a, b) - 1
    return 1 + x * x * ((k + 1) * x + k)


def bump(t, a, span=0.52):
    x = ramp(t, a, a + span)
    return sin(x * 2.23 * pi) * exp(-3.9 * x) * (1 - x) * 2.8


def tint(a, b, k):
    t = sat(k)
    return 0xFF000000 + sum(int(lrp((a >> n) & 255, (b >> n) & 255, t) + 0.5) << n for n in [16, 8, 0])


@lru_cache(2048)
def paint(c, w=0, cap=False, square=False):
    p = sk.Paint(AntiAlias=True, Color=c)
    if w:
        p.setStyle(sk.Paint.kStroke_Style)
        p.setStrokeWidth(w)
        p.setStrokeCap(sk.Paint.kRound_Cap if cap else sk.Paint.kButt_Cap)
        p.setStrokeJoin(sk.Paint.kMiter_Join if square else sk.Paint.kRound_Join)
    return p


class Pen(BasePen):
    def __init__(self):
        super().__init__(None)
        self.p = sk.Path()

    def _moveTo(self, p):
        self.p.moveTo(*p)

    def _lineTo(self, p):
        self.p.lineTo(*p)

    def _curveToOne(self, a, b, c):
        self.p.cubicTo(*a, *b, *c)

    def _qCurveToOne(self, a, b):
        self.p.quadTo(*a, *b)

    def _closePath(self):
        self.p.close()


@lru_cache(512)
def path(s):
    pen = Pen()
    parse_path(s, pen)
    return pen.p


def linepath(points):
    p = sk.Path().moveTo(*points[0])
    for x, y in points[1:]:
        p.lineTo(x, y)
    return p


def segment(p, a, b):
    m = sk.PathMeasure(p, False, 4)
    q = sk.Path()
    m.getSegment(m.getLength() * a, m.getLength() * b, q, True)
    return q


def at(p, u):
    m = sk.PathMeasure(p, False, 4)
    point, _ = m.getPosTan(m.getLength() * sat(u))
    return (point.x(), point.y())


@lru_cache(20)
def svg(key):
    if key == "The":
        top = LOGO.read_text().split('<g stroke="#262722"')[0] + "</g></g></svg>"
        data = top
    elif key == "relu":
        data = (ART / "relu.svg.in").read_text().replace("@active@", "1")
    else:
        data = (ART / (key + ".svg")).read_text()
    return sk.SVGDOM.MakeFromStream(sk.MemoryStream(data.encode(), True))


@lru_cache(16)
def face(emph):
    # Regular, Medium and Bold are system faces on the Mac that rendered the game.
    return sk.FontMgr.RefDefault().matchFamilyStyle(
        "Avenir Next", sk.FontStyle(400 + 50 * emph, 5, sk.FontStyle.kUpright_Slant)
    )


# Numerals follow the square stroke ends and flat seats of the Trace lettering.
DIGITS = {
    "0": "M0 -41 C22 -41 31 -25 31 0 C31 25 22 41 0 41 C-22 41 -31 25 -31 0 C-31 -25 -22 -41 0 -41Z",
    "1": "M-26 -22 L0 -41 H5 V40 M-23 40 H32",
    "2": "M-30 -15 C-30 -34 -16 -41 0 -41 C16 -41 29 -34 29 -17 C29 0 12 7 -7 15 Q-31 25 -31 41 H34",
    "3": "M-31 -41 H28 V-37 L-5 -5 H3 C23 -5 31 3 31 17 C31 34 18 41 1 41 Q-24 41 -31 23",
    "−": "M-34 0 H34",
    "+": "M-36 0 H36 M0 -36 V36",
    "=": "M-34 -16 H34 M-34 16 H34",
    "X": "M-34 -46 L34 46 M34 -46 L-34 46",
    "O": "M0 -41 C25 -41 38 -25 38 0 C38 25 25 41 0 41 C-25 41 -38 25 -38 0 C-38 -25 -25 -41 0 -41Z",
    "R": "M-29 50V-41 H6 Q33 -41 33 -17 Q33 6 6 6 H-29 M6 6L37 46",
}


class Ink:
    def __init__(self, canvas, portrait):
        self.c = canvas
        self.v = portrait
        self.w, self.h = (1080, 1920) if portrait else (1920, 1080)
        self.cx, self.cy = self.w / 2, self.h / 2

    @contextmanager
    def tr(self, x=0.0, y=0.0, s=1.0, angle=0.0, sy=None):
        self.c.save()
        self.c.translate(x, y)
        if angle:
            self.c.rotate(angle)
        self.c.scale(s, s if sy is None else sy)
        try:
            yield
        finally:
            self.c.restore()

    def fill(self, c):
        self.c.drawColor(c)

    def rect(self, x, y, w, h, c, r=0):
        if w <= 0 or h <= 0:
            return
        b = sk.Rect.MakeXYWH(x, y, w, h)
        if r:
            self.c.drawRoundRect(b, r, r, paint(c))
        else:
            self.c.drawRect(b, paint(c))

    def disc(self, x, y, r, c, w=0):
        if r > 0:
            self.c.drawCircle(x, y, r, paint(c, w))

    def line(self, a, b, w, c, cap=False):
        if w > 0:
            self.c.drawLine(*a, *b, paint(c, w, cap))

    def stroke(self, p, w, c, trim=1, a=0, cap=False, square=False):
        if w < 0.03 or trim <= a:
            return
        if isinstance(p, str):
            p = path(p)
        if trim < 1 or a > 0:
            p = segment(p, a, trim)
        self.c.drawPath(p, paint(c, w, cap, square))

    def shape(self, p, c):
        self.c.drawPath(path(p) if isinstance(p, str) else p, paint(c))

    def bit(self, x, y, r, lit, ink=INK, hot=RED, ratio=0.37):
        if r < 0.06:
            return
        if lit:
            self.disc(x, y, r, hot)
        else:
            self.disc(x, y, r * (1 - ratio / 2), ink, r * ratio)

    def glyph(self, ch, x, y, size, c, stroke=18):
        if size < 0.1:
            return
        with self.tr(x, y, size * 0.01):
            if ch == "⊕":
                self.disc(0, 0, 43, c, 12)
                self.stroke("M-41 0H41 M0 -41V41", 11, c)
            else:
                self.stroke(DIGITS[ch], stroke, c, square=ch not in "03")

    def text(self, word, x, y, size, c, weight=4):
        f = sk.Font(face(weight), size)
        f.setSubpixel(True)
        f.setHinting(sk.FontHinting.kNone)
        f.setEdging(sk.Font.Edging.kAntiAlias)
        r = sk.Rect()
        f.measureText(word, bounds=r)
        self.c.drawString(word, x - r.centerX(), y - r.centerY(), f, paint(c))

    def pin(self, x, y, output):
        with self.tr(x - 7, y - 7):
            svg("pin-out" if output else "pin-in").render(self.c)

    def gate(self, name, x, y, s):
        with self.tr(x, y, s):
            with self.tr(-104, -80):
                svg(name).render(self.c)
            self.pin(62, 0, True)
            for h in [0] if name == "relu" else [-16, 16]:
                self.pin(-62, h, False)

    def brackets(self, x, y, w, h, weight, c, tail=17):
        for s in [-1, 1]:
            side = x + s * w / 2
            self.stroke(
                linepath(
                    [
                        (side - s * tail, y - h / 2),
                        (side, y - h / 2),
                        (side, y + h / 2),
                        (side - s * tail, y + h / 2),
                    ]
                ),
                weight,
                c,
                square=True,
            )

    def trail(self, p, u, c, w=6, run=0.17, dot=11):
        if u <= 0 or u > 1 + run:
            return
        self.stroke(p, w, c, min(1, u), max(0, u - run), True)
        if dot and 0 <= u <= 1:
            x, y = at(p, u)
            self.disc(x, y, dot, c)
