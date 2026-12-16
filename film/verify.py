"""Decode all deliverables, check presentation time and the seam, measure decoded AAC."""

import json
import re
import subprocess
import sys
from fractions import Fraction
from pathlib import Path

import numpy as np
from scipy.io import wavfile


def check(path, w, h, seconds):
    raw = subprocess.check_output(["ffprobe", "-v", "error", "-show_streams", "-of", "json", path])
    v, a = json.loads(raw)["streams"]
    assert (v["codec_name"], v["width"], v["height"], v["pix_fmt"]) == ("h264", w, h, "yuv420p")
    assert v["color_space"] == v["color_primaries"] == v["color_transfer"] == "bt709"
    assert Fraction(v["avg_frame_rate"]) == Fraction(v["r_frame_rate"]) == 60
    assert (a["codec_name"], a["channels"], int(a["sample_rate"])) == ("aac", 2, 48000)
    for track in (v, a):
        assert int(track["start_pts"]) == 0
        assert int(track["duration_ts"]) * Fraction(track["time_base"]) == seconds
    with path.open("rb") as stream:
        head = stream.read(512)
        assert b"moov" in head and b"mdat" not in head
    size = "128:72" if w > h else "72:128"
    f = subprocess.run(
        [
            "ffmpeg",
            "-hide_banner",
            "-nostdin",
            "-nostats",
            "-xerror",
            "-i",
            path,
            "-map",
            "0:v:0",
            "-vf",
            f"scale={size}:flags=area,format=gray",
            "-fps_mode",
            "passthrough",
            "-f",
            "rawvideo",
            "pipe:1",
            "-map",
            "0:a:0",
            "-af",
            "ebur128=peak=true:framelog=verbose",
            "-f",
            "null",
            "-",
        ],
        capture_output=True,
        check=True,
    )
    frames = np.frombuffer(f.stdout, np.uint8).reshape(-1, 72 * 128)
    assert int(v["nb_frames"]) == len(frames) == 60 * seconds
    seam = float(np.abs(frames[0].astype(np.int16) - frames[-1]).mean())
    assert seam < 2.0
    assert np.min(frames.mean(axis=1)) > 12
    assert frames.max(axis=1).min() > 95, "Empty frame at a cut"
    result = f.stderr.decode().split("Summary:")[-1]
    lufs = float(re.search(r"I:\s+([-\d.]+)", result)[1])
    peak = float(re.search(r"Peak:\s+([-\d.]+)", result)[1])
    assert -15.5 <= lufs <= -13 and peak <= -1, (path.name, lufs, peak)
    # AAC can add end padding. Check sample alignment against the mix, including the first beat.
    rate, ref = wavfile.read(path.parent / "Edit" / ("Launch.wav" if w > h else "Short.wav"))
    assert rate == 48000 and ref.shape == (rate * seconds, 2)
    data = subprocess.check_output(
        [
            "ffmpeg",
            "-v",
            "error",
            "-xerror",
            "-nostdin",
            "-i",
            path,
            "-vn",
            "-c:a",
            "pcm_f32le",
            "-f",
            "f32le",
            "-",
        ]
    )
    decoded = np.frombuffer(data, "<f4").reshape(-1, 2)
    assert len(ref) <= len(decoded) < len(ref) + 1024

    def min_snr(samples):
        error = np.mean(np.square(ref[:samples] - decoded[:samples]), axis=0)
        return (10 * np.log10(np.mean(np.square(ref[:samples]), axis=0) / error)).min()

    snr = min_snr(len(ref))
    attack = min_snr(1024)
    assert snr > 29 and attack > 26, (path.name, "Check mix and first transient", snr, attack)
    print(
        f"{path.name} | {w}×{h} {seconds}s {len(frames)} frames | {lufs} LUFS {peak} dBTP | seam {seam:.3f}/255 | vs mix {snr:.1f} dB SNR, attack {attack:.1f} dB"
    )


if __name__ == "__main__":
    folder = Path(sys.argv[1])
    for name, w, h, d in [
        ("Launch-4K", 3840, 2160, 32),
        ("Launch-1080p", 1920, 1080, 32),
        ("Short-9x16", 1080, 1920, 10),
    ]:
        check(folder / f"The-Thinking-Circuit-{name}.mp4", w, h, d)
