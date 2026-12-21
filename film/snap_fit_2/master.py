"""Print eight pieces to both native and listening masters using the same sample clock."""

import argparse
import json
from pathlib import Path

import numpy as np
from board import SLOTS, SR, measure, render, save, voice
from score import make


def balance(raw):
    # A linked, stereo transient trim affects only the tallest summits and maintains
    # exactly the same gain in both channels and in each stem. No beat-level automation.
    summed = raw[:, :2] + raw[:, 2:]
    start, _ = measure(summed)
    gain = 10 ** ((-21.7 - start) / 20)
    edge = gain * np.abs(raw[:, :2] + raw[:, 2:]).max(axis=1)
    if np.max(edge) > 0.616:
        from scipy.ndimage import gaussian_filter1d, maximum_filter1d

        high = maximum_filter1d(edge, size=481)
        scale = np.minimum(1, 0.593 / np.maximum(high, 0.001))
        gain = gain * gaussian_filter1d(scale, 82, mode="nearest")[:, None]
    return gain


def master(s):
    raw = render(s)
    raw *= balance(raw)
    total = np.rint((raw[:, :2] + raw[:, 2:]) * 32768)
    lead = np.rint(raw[:, 2:] * 32768)
    stems = np.column_stack((total - lead, lead))
    assert np.max(abs(total)) < 32768 and np.max(abs(stems)) < 32768
    assert not stems[[0, -1]].any()
    game, mix = stems.astype("<i2"), total.astype("<i2")
    assert np.array_equal(game[:, :2].astype(int) + game[:, 2:], mix)
    return game, mix


def album(dest):
    for folder in ("music", "FLAC"):
        (dest / folder).mkdir(parents=True, exist_ok=True)
    report = []
    for i in range(1, len(SLOTS) + 1):
        s = make(i)
        game, mix = master(s)
        assert len(game) == s.frames
        save(dest / "music" / s.filename, game, s.title, i)
        save(dest / "FLAC" / f"{i:02} - {s.title}.flac", mix, s.title, i)
        db, tp = measure(mix / 32768)
        report.append(
            {
                "index": i,
                "title": s.title,
                "filename": s.filename,
                "bpm": s.bpm,
                "meter": s.meter,
                "denominator": s.denom,
                "bars": s.bars,
                "frames": s.frames,
                "LUFS": db,
                "dBTP": tp,
                "events": sorted(s.events),
            }
        )
        print(
            f"{i:02} {s.title:15} {s.frames / SR:5.2f}s  {db} LUFS / {tp} dBTP",
            flush=True,
        )
        voice.cache_clear()
    (dest / "score.json").write_text(json.dumps(report, indent=2) + "\n")


if __name__ == "__main__":
    from midi import write
    from verify import verify

    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("destination", type=Path)
    out = ap.parse_args().destination
    if not __debug__:
        ap.error("Run without -O to enable validation.")
    out.mkdir(parents=True, exist_ok=False)
    album(out)
    verify(out)
    write(out / "MIDI")
