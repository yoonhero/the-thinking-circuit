"""Cut on the game clock. Coordinates in 1080-line design space."""

import argparse
import sys
import time

import numpy as np
import skia as sk
from coda import logo, orbit, table, title_xor
from ink import Ink
from opening import equation, slit, tape
from plates import fix, reuse, sort
from portrait import teaser
from relay import iris, rails, seal
from sorter import fold


def shot(canvas, b, v):
    p = Ink(canvas, v)
    if v:
        return teaser(p, b)
    if b < 4:
        tape(p, b)
    elif b < 8:
        equation(p, b)
    elif b < 16:
        fix(p, b - 8)
        slit(p, b - 8)
        seal(p, b - 16)
    elif b < 20:
        rails(p, b - 16)
    elif b < 32:
        sort(p, b - 20)
        iris(p, b - 20)
    elif b < 40:
        fold(p, b - 32)
    elif b < 48:
        t = b - 46
        if t < 0.04:
            reuse(p, b - 40)
        if t > -0.71:
            title_xor(p, t)
    elif b < 52:
        table(p, b - 48)
    elif b < 56:
        orbit(p, b - 52)
    else:
        logo(p, b - 56)


def create(w, h):
    buffer = np.empty((h, w, 4), np.uint8)
    info = sk.ImageInfo.Make(w, h, sk.ColorType.kBGRA_8888_ColorType, sk.AlphaType.kOpaque_AlphaType)
    surface = sk.Surface.MakeRasterDirect(info, buffer, buffer.strides[0])
    return surface, buffer


def draw(surface, width, b, v):
    c = surface.getCanvas()
    c.save()
    k = width / (1080 if v else 1920)
    c.scale(k, k)
    shot(c, b, v)
    c.restore()


def prove(w, beats, outdir, cols, vertical):
    h = round(w * (16 / 9 if vertical else 9 / 16))
    surf, _b = create(w, h)
    d = 5
    rows = (len(beats) + cols - 1) // cols
    sheet = sk.Surface((w + d) * cols + d, (h + d) * rows + d)
    a = sheet.getCanvas()
    a.clear(0xFF9C9990)
    for i, b in enumerate(beats):
        draw(surf, w, b, vertical)
        a.drawImage(surf.makeImageSnapshot(), d + i % cols * (w + d), d + i // cols * (h + d))
    sheet.makeImageSnapshot().save(outdir, sk.kPNG)


def stock(seed=72):
    # Very fine stationary paper tooth. No flickering noise on the solid fields.
    rng = np.random.default_rng(seed)
    px = np.zeros((617, 653, 4), np.uint8)
    px[:, :, :3] = [89, 73, 58]
    px[:, :, 3] = np.rint(np.clip(rng.normal(1.45, 1.7, px.shape[:2]), 0, 6)).astype(np.uint8)
    im = sk.Image.fromarray(px, colorType=sk.ColorType.kRGBA_8888_ColorType)
    return sk.Paint(Shader=im.makeShader(sk.TileMode.kRepeat, sk.TileMode.kRepeat))


def movie(args):
    w = args.width
    h = round(w * (16 / 9 if args.vertical else 9 / 16))
    surf, buf = create(w, h)
    temp, buf2 = create(w, h)
    grain = stock()
    # Integrate fast graphic movement over part of a frame. Keep cuts dry.
    start = time.time()
    n = args.end or (10 if args.vertical else 32) * args.fps
    c = surf.getCanvas()
    for f in range(args.start, n):
        b = f * 2 / args.fps
        quiet = not args.vertical and (
            12.12 < b < 13.45
            or 21.08 < b < 21.98
            or 23.01 < b < 26.15
            or 30.98 < b < 31.39
            or 60.6 < b < 62.93
        )
        k = 1 if quiet else args.samples
        dc = 0.47 * 2 / args.fps
        for i in range(k):
            bt = b + dc * ((i + 0.5) / k - 0.5)
            # Never blend a frame on a cut with its predecessor.
            bt = max(bt, int(b)) if b == int(b) else bt
            draw(surf if not i else temp, w, bt, args.vertical)
            if i:
                c.drawImage(temp.makeImageSnapshot(), 0, 0, paint=sk.Paint(Alphaf=1 / (i + 1)))
        if not args.flat:
            c.drawPaint(grain)
        sys.stdout.buffer.write(memoryview(buf))
        if (f + 1) % 240 == 0 or f == n - 1:
            print(f"frame {f + 1}/{n}  {time.time() - start:.1f} s", file=sys.stderr, flush=True)


if __name__ == "__main__":
    cmd = argparse.ArgumentParser()
    cmd.add_argument("--vertical", action="store_true")
    cmd.add_argument("--width", type=int, default=416)
    cmd.add_argument("--cols", type=int, default=3)
    cmd.add_argument("--beats", type=float, nargs="+")
    cmd.add_argument("--sheet")
    cmd.add_argument("--start", type=int, default=0)
    cmd.add_argument("--end", type=int)
    cmd.add_argument("--fps", type=int, default=60)
    cmd.add_argument("--samples", type=int, default=3)
    cmd.add_argument("--flat", action="store_true")
    args = cmd.parse_args()
    if args.beats:
        prove(args.width, args.beats, args.sheet, args.cols, args.vertical)
    else:
        movie(args)
