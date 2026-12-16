"""Loop the two occupied inputs in the repository wordmark. The title holds still."""

import subprocess
from math import pi, sin
from pathlib import Path

import skia as sk
from ink import (
    INK,
    LOGO,
    PAPER,
    RED,
    TEAL,
    Ink,
    bump,
    ease,
    linepath,
    lrp,
    pop,
    slide,
)
from portrait import BASE, CROSS, X, contact, punch

width, height = 1800, 460
mark = sk.SVGDOM.MakeFromStream(sk.MemoryStream(LOGO.read_bytes(), True))


def header(p, t):
    p.fill(PAPER)
    with p.tr(72, 79, 0.91):
        mark.render(p.c)
    # The lower number starts on the upper contact. Let the other plug move last.
    grab = slide(t, 1.18, 1.955)
    move = ease(t, 1.72, 2.04)
    ends = [
        (1115 - 53 * sin(move * pi), lrp(274, 186, move)),
        (1115 - 128 * sin(grab * pi), lrp(186, 274, grab)),
    ]
    show = 1 - ease(t, 4.53, 4.97) + ease(t, 5.16, 5.72)
    if t >= 5:
        ends = [(1115, 274), (1115, 186)]
    for j, (x, y) in enumerate(ends):
        start = (867, 102 + j * 256)
        held = j == 1 and 1.106 < t < 1.987
        wire = linepath([start, (x, y)])
        p.stroke(wire, 21, PAPER, show, cap=True)
        p.stroke(wire, 7 if held else 6, RED if held else INK, show, cap=True)
        for at, col in [(2.19, TEAL), (5.72, RED)]:
            p.trail(wire, (t - at - 0.064 * j) / (0.49 - 0.064 * j), col, 9, 0.28, 11)
        if held:
            p.disc(x, y, 12, RED)
        elif j == 0 and 0 < move < 1:
            p.disc(x, y, 8, INK)
        r = 62 * (1 + 0.088 * bump(t, 2.16 + 0.064 * j, 0.38))
        p.disc(*start, r, PAPER)
        p.disc(*start, r, INK, 6)
        p.glyph("31"[j], *start, r * 1.04, INK)

    flow = linepath([(1456, 230), (1543, 230)])
    p.stroke(flow, 6, INK)
    for at, col in [(2.76, TEAL), (6.29, RED)]:
        p.trail(flow, (t - at) / 0.235, col, 9, 0.4, 11)
    p.gate("sub", 1285.5, 230, 2.75)
    for j in range(2):
        contact(p, 1115, 274 - 88 * j, 2 * (t - 1.97 - 0.044 * j), TEAL, 24)

    fail = 1 - ease(t, 1.08, 1.4) + pop(t, 6.49, 6.9, 1.21)
    passed = pop(t, 2.95, 3.35, 1.72) - ease(t, 4.44, 4.83)
    color = TEAL if passed > 0.001 else RED if fail > 0.001 else INK
    p.brackets(1620, 230, 154, 162, 6, color, 17)
    if fail > 0:
        p.glyph("−", 1588, 230, 52 * fail, RED)
        p.glyph("2", 1649, 230, 70 * fail, RED)
    if passed > 0:
        p.glyph("2", 1620, 230, 79 * passed, TEAL)
        with p.tr(1620 - X * 0.32, 230 - BASE * 0.32, 0.32):
            punch(p, (t - 3) * 2.3)
    if 0.52 < t < 2.5:
        k = pop(t, 0.52, 0.88, 1.08) * (1 - ease(t, 2.12, 2.5))
        s = slide(t, 0.52, 1.083)
        x, y = ends[1]
        x += 6 + 110 * ease(t, 2.11, 2.5) - 120 * (1 - s)
        y += 6 + 70 * ease(t, 2.11, 2.5) + 103 * (1 - s)
        k *= 1 - 0.226 * bump(t, 1.10, 0.48) + 0.115 * bump(t, 1.96, 0.36)
        with p.tr(x, y, 0.52 * k, -5):
            p.stroke(CROSS, 14, PAPER)
            p.shape(CROSS, INK)


if __name__ == "__main__":
    folder = Path(__file__).resolve().parent / "build"
    folder.mkdir(exist_ok=True)
    # A shared palette keeps the paper and thin black rules stationary between frames.
    surface = sk.Surface(width, height)
    pen = Ink(surface.getCanvas(), False)
    header(pen, 4.32)
    surface.makeImageSnapshot().save(str(folder / "title.png"), sk.kPNG)
    cmd = [
        "ffmpeg",
        "-nostdin",
        "-v",
        "error",
        "-xerror",
        "-y",
        "-f",
        "rawvideo",
        "-pixel_format",
        "rgba",
        "-video_size",
        f"{width}x{height}",
        "-framerate",
        "25",
        "-i",
        "pipe:0",
        "-filter_complex_threads",
        "3",
        "-filter_complex",
        "[0:v]split[x][y];[x]palettegen=stats_mode=diff[p];[y][p]paletteuse=dither=none:diff_mode=rectangle",
        "-loop",
        "0",
        str(folder / "title.gif"),
    ]
    with subprocess.Popen(cmd, stdin=subprocess.PIPE) as enc:
        for n in range(175):
            header(pen, n / 25)
            enc.stdin.write(surface.makeImageSnapshot().tobytes())
    if enc.returncode:
        raise SystemExit(enc.returncode)
