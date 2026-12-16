"""Build the offscreen film recorder against the game's own campaign_test target."""

import concurrent.futures
import shlex
import shutil
import subprocess
import sys
from pathlib import Path

app = Path.cwd() / "app"
src = Path(__file__).resolve().parent
b = Path(sys.argv[1]).resolve()
folder = Path(sys.argv[2]).resolve()
folder.mkdir(parents=True, exist_ok=True)
shutil.copytree(b / "art", folder / "art", dirs_exist_ok=True)
q = b / "CMakeFiles/campaign_test.dir"
flags = (q / "flags.make").read_text().splitlines()
original = (app / "draw_metal.mm").read_text()
start = original.index("      SDL_Surface* s =\n", original.index("    if (shot) {"))
end = original.index("      shot_path_.clear();", start)
modified = (original[:start] + "      film_emit(shot.contents, (int)w,(int)h);\n" + original[end:]).replace(
    "namespace nnc {",
    "void film_emit(const void*,int,int);\nextern float film_x,film_y;\nnamespace nnc {",
    1,
)
modified = modified.replace(
    "          symbol ? [NSImage",
    '          name=="recording-pointer" ? NSCursor.arrowCursor.image :\n          symbol ? [NSImage',
    1,
)
for attr in ["x", "y"]:
    modified = modified.replace(f"offset_.{attr}) * density_", f"offset_.{attr}-film_{attr}) * density_")
    for side in ["top_left", "bottom_right"]:
        modified = modified.replace(f"{side}.{attr} * density_", f"({side}.{attr}-film_{attr}) * density_")
modified = modified.replace("img.size.width * 4", "img.size.width * 10").replace(
    "img.size.height * 4", "img.size.height * 10"
)
ims = folder / "film_metal.mm"
ims.write_text(modified)
files = [
    app / f
    for f in [
        "editor.cpp",
        "intro.cpp",
        "tray.cpp",
        "cable_board_motion.cpp",
        "capture.cpp",
        "clipboard.mm",
        "debugger.cpp",
        "platform.mm",
        "input.cpp",
    ]
] + [ims, src / "tap.mm"]


def obj(file):
    out = folder / (file.name + ".o")

    name = "OBJCXX" if file.suffix == ".mm" else "CXX"
    args = shlex.split(
        " ".join(
            s.split(" = ")[1] for s in flags if s.startswith((name + "_INCLUDES = ", name + "_FLAGS = "))
        )
    )
    subprocess.run(
        ["/usr/bin/clang++", *args, "-I" + str(app), "-include", src / "clock.hpp", "-c", file, "-o", out],
        cwd=b,
        check=True,
    )
    return str(out)


with concurrent.futures.ThreadPoolExecutor(7) as pool:
    objs = list(pool.map(obj, files))
line = shlex.split((q / "link.txt").read_text())
line[line.index("CMakeFiles/campaign_test.dir/campaign_test.mm.o") : line.index("-o")] = objs
line[line.index("-o") + 1] = str(folder / "tap")
subprocess.run(line, cwd=b, check=True)
