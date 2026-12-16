import re
import subprocess as sp
from pathlib import Path

import numpy as np
from scipy.io import wavfile

tmp = Path(__file__).resolve().parents[1] / "build"
media = tmp / "release-media"
(media / "screenshots").mkdir(exist_ok=True, parents=True)


def path(n):
    return tmp / "shots" / f"{n}.mp4" if n in [2, 3] else tmp / "store" / f"{n}.mp4"


def events(n):
    if n in [2, 3]:
        return (tmp / "shots" / f"{n}.events").read_text().splitlines()
    return re.findall(r"^cue (\d+ \w+)", (tmp / "store" / f"cue{n}.txt").read_text(), flags=re.M)


shots = [(4, 660), (5, 960), (2, 360), (6, 390), (3, 240), (7, 150)]
count = sum(frames for n, frames in shots)
assert count == 46 * 60


def soundtrack(shots, wav):
    full = np.zeros(sum(frames for _, frames in shots) * 800, np.float64)
    offset = 0
    for n, frames in shots:
        for row in events(n):
            at, name = row.split()
            if int(at) < frames:
                index = offset + int(at) * 800
                sound = np.fromfile(tmp / "cues" / (name + ".f32"), "<f4")
                size = min(len(sound), len(full) - index)
                full[index : index + size] += sound[:size]
        offset += frames * 800
    level = min(2.6, 0.84 / max(0.01, np.max(np.abs(full))))
    wavfile.write(wav, 48000, np.rint(full * level * 32767).astype("<i2"))


args = ["ffmpeg", "-y", "-v", "error", "-nostdin", "-xerror"]
filters = []
for j, (n, frames) in enumerate(shots):
    args.extend(["-threads", "2", "-i", str(path(n))])
    filters.append(
        f"[{j}:v]trim=end_frame={frames},fps=30,setpts=PTS-STARTPTS,scale=1920:1080:flags=lanczos+accurate_rnd:in_range=full:out_color_matrix=bt709:out_range=tv,format=yuv420p,setsar=1[v{j}]"
    )
wav = tmp / "store" / "cues.wav"
soundtrack(shots, wav)
filters.append("".join(f"[v{i}]" for i in range(len(shots))) + f"concat=n={len(shots)}:v=1:a=0[program]")


def still(n, frame, name):
    target = media / "screenshots" / name
    sp.run(
        [
            "ffmpeg",
            "-v",
            "error",
            "-nostdin",
            "-y",
            "-threads",
            "2",
            "-ss",
            str(frame / 60),
            "-i",
            str(path(n)),
            "-filter_threads",
            "2",
            "-vf",
            "scale=1920:1080:flags=lanczos+accurate_rnd,format=rgb24",
            "-frames:v",
            "1",
            str(target),
        ],
        check=True,
    )


for n, f, name in [
    (5, 259, "01-maximum.png"),
    (4, 406, "02-reversed.png"),
    (8, 52, "03-threshold.png"),
    (2, 345, "04-relu.png"),
    (3, 169, "05-reuse.png"),
    (9, 359, "06-replay.png"),
]:
    still(n, f, name)
sp.run(
    args
    + [
        "-i",
        str(wav),
        "-filter_complex_threads",
        "3",
        "-filter_complex",
        ";".join(filters),
        "-map",
        "[program]",
        "-map",
        "6:a:0",
        "-c:v",
        "libx264",
        "-preset",
        "medium",
        "-crf",
        "10",
        "-threads",
        "5",
        "-g",
        "60",
        "-pix_fmt",
        "yuv420p",
        "-colorspace",
        "bt709",
        "-color_trc",
        "bt709",
        "-color_primaries",
        "bt709",
        "-movflags",
        "+faststart",
        "-c:a",
        "alac",
        "-metadata",
        "title=The Thinking Circuit Demo | Gameplay",
        str(media / "trailer-master.mov"),
    ],
    check=True,
)
print("Finished", len(shots), "clips", count // 2, "frames at 30 fps")

for n, lang in [(10, "en"), (11, "ko")]:
    wav = tmp / "store" / f"navigation-{lang}.wav"
    soundtrack([(n, 540)], wav)
    sp.run(
        [
            "ffmpeg",
            "-y",
            "-nostdin",
            "-v",
            "error",
            "-xerror",
            "-i",
            path(n),
            "-i",
            wav,
            "-filter_threads",
            "3",
            "-vf",
            "scale=1920:1080:flags=lanczos+accurate_rnd:in_range=full:out_color_matrix=bt709:out_range=tv,format=yuv420p",
            "-threads",
            "4",
            "-colorspace",
            "bt709",
            "-color_primaries",
            "bt709",
            "-color_trc",
            "bt709",
            "-c:v",
            "libx264",
            "-g",
            "60",
            "-crf",
            "13",
            "-preset",
            "veryfast",
            "-c:a",
            "aac",
            "-aac_coder",
            "fast",
            "-b:a",
            "192k",
            "-af",
            "pan=stereo|c0=c0|c1=c0",
            "-movflags",
            "+faststart+write_colr",
            "-metadata",
            "title=The Thinking Circuit · Try / Main menu / Continue",
            media / f"navigation-{lang}.mp4",
        ],
        check=True,
    )
