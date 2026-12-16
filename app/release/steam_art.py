"""Render Steam's store and library formats from the native Trace and gate art."""

import argparse
from pathlib import Path
import subprocess
import tempfile
from xml.etree import ElementTree as ET

ROOT = Path(__file__).resolve().parents[2]
ART = ROOT / "app/art"
TRACE = ROOT / "docs/design/brand/thinking-circuit/type/07.svg"
PAPER = "#f9f7ef"
RUST = "#e24716"


def asset(path, x, y, w, h):
    # Nest vectors directly. Rasterizing the small pin images before scaling blurs their rings.
    svg = ET.fromstring(path.read_text().replace("@active@", "1"))
    svg.attrib.update(x=str(x), y=str(y), width=str(w), height=str(h))
    # add.svg and sub.svg use the same local IDs for their engraving masks.
    text = ET.tostring(svg, encoding="unicode")
    for key in ("body", "inside"):
        unique = f"{path.stem}-{key}"
        text = text.replace(f'id="{key}"', f'id="{unique}"').replace("#" + key, "#" + unique)
    return text


def place(x, y, scale, drawing):
    return f'<g transform="translate({x} {y}) scale({scale})">{drawing}</g>'


def mark(x, y, width, is_demo):
    # The demo suffix is part of the title. Align its cap height with "The".
    demo = f"""<g transform="translate(462 10)" fill="none" stroke="{RUST}" stroke-width="9">
      <path d="M5 4.5H15 Q35 4.5 35 25T15 45.5H5Z
               M79 4.5H52V45.5H79 M52 24H76
               M94 50V5H96L111 30L126 5H128V50"/>
      <rect x="145" y="4.5" width="32" height="41" rx="16"/>
    </g>"""
    return place(x, y, width / 655, asset(TRACE, 0, 0, 655, 332) + (demo if is_demo else ""))


def paper(width, height, top=0, pitch=24):
    return f"""<rect width="{width}" height="{height}" fill="{PAPER}"/>
      <defs><pattern id="dots" width="{pitch}" height="{pitch}" patternUnits="userSpaceOnUse">
        <circle cx="{pitch/2}" cy="{pitch/2}" r="{pitch * .054}" fill="#cccec3"/>
      </pattern></defs>
      <rect y="{top}" width="{width}" height="{height-top}" fill="#fbfbf7"/>
      <rect y="{top}" width="{width}" height="{height-top}" fill="url(#dots)"/>"""


def wire(path, weight=6):
    return f'<path d="{path}" stroke="#141519" stroke-width="{weight}" stroke-linejoin="round" fill="none"/>'


def gate(name, x, y, scale):
    source = "relu.svg.in" if name == "relu" else name + ".svg"
    body = asset(ART / source, -104, -80, 208, 160)
    body += asset(ART / "pin-out.svg", 55, -7, 14, 14)
    for pin in ([0] if name == "relu" else [-16, 16]):
        body += asset(ART / "pin-in.svg", -69, pin-7, 14, 14)
    return place(x, y, scale, body)


def maximum():
    # This is the same fan-out as lesson 2-1. No UI, numerals or promotional copy.
    return (wire("M-8 484H192 M-8 640H134V548H192 M134 640H730L792 548 "
                 "M440 516H492 M740 516H753L785 484H792 M1040 516H1240")
            + '<circle cx="134" cy="640" r="9" fill="#141519"/>'
            + gate("sub", 316, 516, 2) + gate("relu", 616, 516, 2) + gate("add", 916, 516, 2)
            + f'<circle cx="1104" cy="516" r="17" fill="{RUST}"/>')


def portrait(width, height, is_demo):
    # Keep the subtraction and the active ReLU at full reading size on narrow covers.
    origin = height - 468
    c = width // 2
    board = (wire(f"M-10 54H{c-186} M-10 150H{c-186} M{c+186} 102H{width-46}V214H46V374H{c-186} "
                  f"M{c+186} 374H{width+10}", 9)
             + gate("sub", c, 102, 3) + gate("relu", c, 374, 3)
             + f'<circle cx="{width-52}" cy="374" r="22" fill="{RUST}"/>')
    return (paper(width, height, origin - 30)
            + mark(width * .07, (origin-30 - width * .86 * 332/655)/2, width * .86, is_demo)
            + place(0, origin, 1, board))


def hero():
    # Steam places the transparent library logo over the centre of this illustration.
    return (paper(3840, 1240, pitch=64)
            + wire("M-20 458H76 M-20 586H76 M572 522H656 M1152 522H1190V170H2680V434H2846 "
                   "M-20 980H2520L2846 658 M3714 546H3860 M20 586V980", 18)
            + gate("sub", 324, 522, 4) + gate("relu", 904, 522, 4) + gate("add", 3280, 546, 7)
            + f'<circle cx="1190" cy="360" r="54" fill="{RUST}"/>'
            + f'<circle cx="2360" cy="980" r="54" fill="{RUST}"/>')


def render(path, width, height, drawing):
    svg = f"""<svg xmlns="http://www.w3.org/2000/svg" xmlns:xlink="http://www.w3.org/1999/xlink"
        width="{width}" height="{height}">{drawing}</svg>"""
    subprocess.run(["rsvg-convert", "-o", path], input=svg.encode(), check=True)


def generate(folder, is_demo):
    folder.mkdir(parents=True, exist_ok=True)
    render(folder/"main.png", 1232, 706, paper(1232, 706, 382) + mark(310, 36, 612, is_demo) + maximum())
    for name in ("header", "library-header"):
        render(folder/(name+".png"), 920, 430,
               f'<rect width="920" height="430" fill="{PAPER}"/>' + mark(104, 34, 712, is_demo))
    render(folder/"small.png", 462, 174,
           f'<rect width="462" height="174" fill="{PAPER}"/>' + mark(72, 6, 318, is_demo))
    render(folder/"vertical.png", 748, 896, portrait(748, 896, is_demo))
    render(folder/"library-capsule.png", 600, 900, portrait(600, 900, is_demo))
    render(folder/"library-hero.png", 3840, 1240, hero())
    render(folder/"library-logo.png", 1280, 649, mark(0, 0, 1280, is_demo))
    render(folder/"shortcut.png", 256, 256, asset(ART / "icon.svg", 0, 0, 256, 256))
    with tempfile.TemporaryDirectory() as temp:
        image = Path(temp)/"app.png"
        render(image, 184, 184, f'<rect width="184" height="184" fill="{PAPER}"/>'
               + asset(ART / "icon.svg", -47, -47, 278, 278))
        subprocess.run(["sips", "-s", "format", "jpeg", "-s", "formatOptions", "best", image,
                        "--out", folder/"app.jpg"], check=True, stdout=subprocess.DEVNULL)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    root = parser.parse_args().folder
    generate(root/"art", True)
    generate(root/"base-art", False)
