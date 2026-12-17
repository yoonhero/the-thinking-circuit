"""Create a relocatable demo without picking up stale assets, DLLs or local player data."""
import argparse
import os
from pathlib import Path
import struct
import subprocess
import tempfile
from zipfile import ZipFile, ZIP_DEFLATED


def check_executable(exe):
    with exe.open("rb") as binary:
        if binary.read(2) != b"MZ":
            raise ValueError("Expected a Windows executable")
        binary.seek(60)
        binary.seek(struct.unpack("<I", binary.read(4))[0])
        if binary.read(6) != b"PE\x00\x00\x64\x86":
            raise ValueError("Expected x86-64 PE")
        binary.seek(18, 1)  # Remaining COFF header.
        if binary.read(2) != b"\x0b\x02":
            raise ValueError("Expected PE32+")
        binary.seek(68 - 2, 1)  # Subsystem in the optional header.
        if binary.read(2) != b"\x02\x00":
            raise ValueError("Expected a GUI executable")


def package(output, exe, files, runner, check):
    check_executable(exe)
    folder = exe.stem
    entries = {folder + "/" + exe.name: exe}
    for path in files:
        destination = "art/" + path.name if path.parent.name == "art" else path.name
        name = folder + "/" + destination
        if name in entries or not path.is_file() or not path.stat().st_size:
            raise ValueError(f"Duplicate or missing input {path}")
        entries[name] = path
    with tempfile.TemporaryDirectory(dir=output.parent) as scratch:
        stage = Path(scratch)
        archive = stage / output.name
        with ZipFile(archive, "w", ZIP_DEFLATED) as z:
            for name, path in entries.items():
                z.write(path, name)
        with ZipFile(archive) as z:
            if z.testzip() is not None:
                raise ValueError("CRC failure")
            if check:
                dest = stage / "테스트 Build"
                z.extractall(dest)

                def run(*args):
                    subprocess.run([*runner, dest / folder / exe.name, *args],
                                   env={**os.environ, "SDL_VIDEO_DRIVER": "no-video-allowed"},
                                   cwd=stage, check=True, timeout=180)

                run("--script", "lobby")
                run("--script", "keyboard")
                crop = stage / "회로 캡처.png"
                # Relative argv also works when Wine maps the host directory to a drive letter.
                run("--preset", "right", "--crop-png", crop.name)
                header = crop.read_bytes()[:24]
                if (header[:8] != b"\x89PNG\r\n\x1a\n" or
                        struct.unpack(">II", header[16:24]) != (800, 420)):
                    raise ValueError("Invalid 2x circuit capture")
        archive.replace(output)
    print(output)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("output", type=Path)
    parser.add_argument("exe", type=Path)
    parser.add_argument("files", nargs="+", type=Path)
    parser.add_argument("--check", action="store_true")
    parser.add_argument("--runner", nargs="*", default=[])
    args = parser.parse_args()
    package(args.output.resolve(), args.exe, args.files, args.runner, args.check)
