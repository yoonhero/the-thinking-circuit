"""Build a Mac playtest ZIP or stage a notarized demo for a local SteamPipe preview."""

import argparse
import hashlib
import os
from pathlib import Path
import plistlib
import re
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
NAME = "The Thinking Circuit Demo"
BUNDLE = NAME + ".app"
ARCHS = ("arm64", "x86_64")
TRACKS = ("01-Crossed-Wires", "02-One-More", "03-Now-You-Dont", "04-Mind-the-Step",
          "05-Two-Floors-Down", "06-Time-and-a-Half", "07-Swap-Meet", "08-Just-One")


def require(ok, reason):
    if not ok:
        raise ValueError(reason)


def check_files(app, steam):
    # A stale build directory can contain validly signed files left from earlier targets.
    c = app/"Contents"
    files = {c/"Info.plist", c/"MacOS"/NAME, c/"_CodeSignature/CodeResources",
             c/"Resources/Trace.icns", c/"Resources/ThirdPartyNotices.txt"}
    if steam and (c/"CodeResources").is_file():
        # The stapled ticket is separate from the code signature. stapler validates it below.
        files.add(c/"CodeResources")
    art = "icon.png add.svg sub.svg addc.svg mulc.svg relu.svg relu-on.svg pin-in.svg pin-out.svg chip.svg trace.svg"
    files.update(c/"Resources/art"/name for name in art.split())
    files.update(c/"Resources/music"/(name + ".flac") for name in TRACKS)
    for path in app.rglob("*"):
        require(not path.is_symlink() and (path.is_dir() or path in files),
                f"Unexpected file in demo bundle: {path}")
    for path in files:
        require(path.is_file() and path.stat().st_size > 0, f"Missing {path.name}")


def check_soundtrack(music):
    # The rehearsal scores use the very same resource names and lengths.
    lines = (HERE/"soundtrack.sha256").read_text(encoding="ascii").splitlines()
    expected = {name: digest for digest, name in (line.split() for line in lines)}
    require(len(lines) == len(TRACKS) and set(expected) == {track + ".flac" for track in TRACKS},
            "Incomplete soundtrack manifest")
    for name, digest in expected.items():
        require(hashlib.sha256((music/name).read_bytes()).hexdigest() == digest,
                f"Expected the approved Snap Fit 2 recording for {name}")


def signed_entitlements(app, arch):
    result = subprocess.run(["codesign", "-d", "--arch", arch, "--entitlements", "-", "--xml", app],
                            capture_output=True, check=True)
    return plistlib.loads(result.stdout) if result.stdout else {}


def check_bundle(app, steam):
    require(app.name == BUNDLE and not app.is_symlink(), f"Expected {BUNDLE}")
    check_files(app, steam)
    c = app/"Contents"
    check_soundtrack(c/"Resources/music")
    info = plistlib.loads((c/"Info.plist").read_bytes())
    require(info["CFBundleIdentifier"] == "io.github.yoonhero.the-thinking-circuit.demo.e1-31"
            and info["CFBundleExecutable"] == NAME and info["LSMinimumSystemVersion"] == "13.0",
            "Wrong demo bundle or deployment target")
    version, build = info["CFBundleShortVersionString"], info["CFBundleVersion"]
    require(re.fullmatch(r"[0-9]+\.[0-9]+\.[0-9]+", version) and re.fullmatch("[0-9]+", build),
            "Invalid version or build number")
    subprocess.run(["codesign", "--verify", "--all-architectures", "--strict", "--deep", app], check=True)
    exe = c/"MacOS"/NAME
    require(os.access(exe, os.X_OK), "Missing execute permission")
    subprocess.run(["lipo", exe, "-verify_arch", *ARCHS], check=True)
    for arch in ARCHS:
        deps = subprocess.check_output(["otool", "-arch", arch, "-L", exe], text=True)
        for lib in deps.splitlines()[1:]:
            require(lib.strip().startswith(("/System/Library/", "/usr/lib/")), f"Non-system library: {lib}")
        sig = subprocess.run(["codesign", "-dvv", "--arch", arch, app], capture_output=True,
                             check=True, text=True).stderr
        if steam:
            require("Authority=Developer ID Application:" in sig and "runtime" in sig and "Timestamp=" in sig,
                    "Steam requires a timestamped Developer ID Application build with hardened runtime")
            require(signed_entitlements(app, arch) == plistlib.loads((HERE/"steam-entitlements.plist").read_bytes()),
                    "Unexpected Steam overlay entitlements")
        else:
            require("Signature=adhoc" in sig, "Use the local CMake demo for the playtest ZIP")
            require(not signed_entitlements(app, arch), "The playtest build must not request Steam privileges")
    if steam:
        subprocess.run(["xcrun", "stapler", "validate", app], check=True)
        subprocess.run(["spctl", "--assess", "--type", "execute", app], check=True)
    return version, build


def steam_preview(base, demo, depot):
    for value in (base, demo, depot):
        require(re.fullmatch("[1-9][0-9]{0,9}", value) and int(value) < 2**32, "Supply a positive Steam ID")
    require(base != demo, "The base game and the demo must have different App IDs")
    return f'''"AppBuild"
{{
    "AppID" "{demo}"
    "Desc" "{NAME} macOS"
    "Preview" "1"
    "ContentRoot" "content"
    "BuildOutput" "build-output"
    "Depots"
    {{
        "{depot}"
        {{
            "FileMapping"
            {{
                "LocalPath" "*"
                "DepotPath" "."
                "Recursive" "1"
            }}
        }}
    }}
}}
'''


def mac_test(app, destination, temp, version, build):
    name = f"The-Thinking-Circuit-Demo-{version}-{build}-macOS-universal"
    folder = temp/name
    folder.mkdir()
    subprocess.run(["ditto", "--norsrc", app, folder/BUNDLE], check=True)
    guide = (HERE/"first-play.txt").read_text(encoding="utf-8").format(version=version, build=build)
    (folder/"START-HERE.txt").write_text(guide, encoding="utf-8")
    archive = destination/(name+".zip")
    subprocess.run(["ditto", "--norsrc", "-c", "-k", "--keepParent", folder, archive], check=True)
    unpacked = temp/"첫 실행"/name
    subprocess.run(["ditto", "-x", "-k", archive, unpacked.parent], check=True)
    require((unpacked/"START-HERE.txt").read_text(encoding="utf-8") == guide, "Missing tester instructions")
    require(check_bundle(unpacked/BUNDLE, False) == (version, build), "Package version mismatch")
    exe = (unpacked/BUNDLE/"Contents/MacOS"/NAME).resolve(strict=True)
    for arch in ARCHS:
        for script in ("lobby", "keyboard", "trace"):
            subprocess.run(["arch", "-"+arch, exe, "--script", script], check=True, timeout=45,
                           env=dict(os.environ, SDL_VIDEO_DRIVER="no-video-allowed"))
    digest = hashlib.sha256(archive.read_bytes()).hexdigest()
    archive.with_suffix(".zip.sha256").write_text(f"{digest}  {archive.name}\n", encoding="ascii")
    (unpacked/BUNDLE).rename(destination/BUNDLE)
    (unpacked/"START-HERE.txt").rename(destination/"START-HERE.txt")


def prepare(args):
    steam = args.mode == "steam-preview"
    if steam:
        vdf = steam_preview(args.base_id, args.demo_id, args.depot_id)
    out = args.output.absolute()
    require(not out.exists(), f"Choose a new output directory: {out}")
    version, build = check_bundle(args.app, steam)
    out.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=out.parent) as work:
        dest = Path(work)/"ready"
        dest.mkdir()
        if steam:
            content = dest/"content"/BUNDLE
            subprocess.run(["ditto", args.app, content], check=True)
            require(check_bundle(content, True) == (version, build), "Staged version mismatch")
            (dest/"preview.vdf").write_text(vdf, encoding="ascii")
            (dest/"build-output").mkdir()
        else:
            mac_test(args.app, dest, Path(work), version, build)
        dest.rename(out)
    print(f"{args.mode} {version} ({build})  {out}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    modes = parser.add_subparsers(dest="mode", required=True)
    test = modes.add_parser("mac-test", help="Test both slices on Apple Silicon with Rosetta")
    preview = modes.add_parser("steam-preview", help="Create a preview script and a clean content root only")
    for mode in (test, preview):
        mode.add_argument("app", type=Path)
        mode.add_argument("output", type=Path)
    for kind in ("base", "demo", "depot"):
        preview.add_argument(f"--{kind}-id", required=True)
    try:
        prepare(parser.parse_args())
    except (ValueError, KeyError, OSError, subprocess.SubprocessError) as error:
        parser.exit(1, f"Preparation failed: {error}\n")
