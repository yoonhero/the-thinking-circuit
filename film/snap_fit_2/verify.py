"""Check the written phrases and the decoded 48 kHz game and listening masters."""

import hashlib
import itertools
import json
import subprocess

import numpy as np
from board import ANSWER, QUESTION, SLOTS, SR, measure
from score import BINARY, CASES, RANK, RECT_PATTERN, RECT_SCALE, TRIPLES, make


def check_phrase(i, s):
    span = s.frames // s.bars
    events = sorted(s.events)
    assert s.frames == span * s.bars
    lead = [e for e in events if e[5] == "lead"]
    assert all(
        t + d <= follow[0] for (t, _, _, d, *_), follow in itertools.pairwise(lead)
    )
    bass = [e for e in events if e[5] == "bass"]
    beats = {(4, 4): (0, 2), (3, 4): (0,), (6, 8): (0, 3)}[s.meter, s.denom]
    assert all(t % span in {round(b * s.unit) for b in beats} for t, *_ in bass)
    assert all(
        t + d <= follow[0] for (t, _, _, d, *_), follow in itertools.pairwise(bass)
    )

    def bar(j):
        return [
            (t % span, voice, n, d) for t, voice, n, d, *_ in lead if t // span == j
        ]

    def notes(j):
        return tuple(e[2] for e in bar(j))

    if i == 1:
        assert notes(0) == QUESTION == (67, 64, 72, 69)
        assert notes(8) == ANSWER == (64, 67, 69, 72)
        assert [r[0] for r in bar(0)] == [0, 12000, 36000, 48000]
        assert notes(4) == notes(24) == QUESTION
        assert notes(28) == ANSWER
        # Answers in the gaps point forward to the inspector's line.
        for start in (0, 24):
            low = [
                (t - start * span, n + 12)
                for t, v, n, d, _, role, _ in events
                if role == "answer"
                and v == ("wire" if start == 0 else "snap")
                and start * span <= t < (start + 2) * span
            ]
            assert low == list(zip((72000, 84000, 168000, 180000), ANSWER, strict=True))
    elif i == 2:
        for j in range(4):
            assert notes(j) == (65, 69, 72, 74)[: j + 1]
    elif i == 3:
        for j in range(5):
            assert notes(j) == (57, 60, 62, 64)[: 4 - j]
        assert notes(12) == notes(13)[::-1] and not notes(14)
    elif i == 4:
        for j, row in enumerate(RECT_PATTERN):
            expect = [
                (round(k * s.unit / 2), RECT_SCALE[value])
                for k, value in enumerate(row)
                if value > 0
            ]
            assert [(t, n) for t, _, n, _ in bar(j)] == expect
            assert all(d < s.unit / 2 for _, _, _, d in bar(j))
    elif i == 5:

        def pitched(j):
            return [
                (t % span, v, n, d, role)
                for t, v, n, d, _, role, _ in events
                if role != "drums" and t // span == j
            ]

        for j in (0, 1, 12, 13):
            assert [
                (t, v, n - 2, d, role) for t, v, n, d, role in pitched(j)
            ] == pitched(j + 2)
    elif i == 6:
        for j in (0, 2, 4, 6, 12):
            assert len(notes(j)) == 4 and notes(j) == notes(j + 1)

            def low(row):
                return [(t % span, n, d) for t, v, n, d, *_ in bass if t // span == row]

            assert low(j) == low(j + 1)
            for a, b in zip(bar(j), bar(j + 1), strict=True):
                assert all(abs(1.5 * a[k] - b[k]) <= 1 for k in (0, 3))
    elif i == 7:
        for start, test in (
            (0, CASES),
            (8, TRIPLES),
            (14, (QUESTION[:2], QUESTION[2:])),
        ):
            for j, vals in enumerate(test, start):
                first = [RANK[k] for k in vals] if start < 14 else list(vals)
                second = sorted(first)
                if len(set(first)) == 1:
                    second = second[:1]
                assert notes(j) == tuple(first + second)
                assert all(
                    (v == "carriage") == (t < span // 2) for t, v, _, _ in bar(j)
                )
    elif i == 8:
        for j, (code, pitches) in enumerate(BINARY):
            active = [
                (round((k / 2 + k % 2 / 6) * s.unit), {"1": "pulse", "2": "shard"}[bit])
                for k, bit in enumerate(code)
                if bit in "12"
            ]
            assert [(t, v) for t, v, _, _ in bar(j)] == active and notes(j) == tuple(
                pitches
            )
        assert notes(12) == QUESTION and notes(14) == ANSWER
        assert notes(0) == notes(4)
        assert [v for _, v, _, _ in bar(0)] == [
            "shard" if v == "pulse" else "pulse" for _, v, _, _ in bar(4)
        ]
        for j, (code, _) in enumerate(BINARY):
            assert len(code) == 8 and set(code) <= set("0123")
            assert all(
                t + d <= s.unit * (k // 2 + (1 if k % 2 else 2 / 3))
                for (t, _, _, d), k in zip(
                    bar(j), (k for k, v in enumerate(code) if v in "12"), strict=True
                )
            )
    return {
        "lead": len(lead),
        "bass": len(bass),
        "bass_beats": [b + 1 for b in beats],
        "opening": [list(notes(j)) for j in range(5)],
    }


def decode(path, ch, frames):
    header = path.read_bytes()[:26]
    assert header[:4] == b"fLaC" and (header[4] & 127) == 0
    spec = int.from_bytes(header[18:26], "big")
    assert (
        spec >> 44,
        ((spec >> 41) & 7) + 1,
        ((spec >> 36) & 31) + 1,
        spec % 2**36,
    ) == (SR, ch, 16, frames)
    data = subprocess.check_output(
        [
            "ffmpeg",
            "-nostdin",
            "-xerror",
            "-v",
            "error",
            "-i",
            path,
            "-map",
            "0:a:0",
            "-f",
            "s16le",
            "-",
        ]
    )
    x = np.frombuffer(data, "<i2").reshape(frames, ch).astype("int32")
    assert np.abs(x).max() < 32767 and not x[[0, -1]].any()
    return x


def verify(out):
    if not __debug__:
        raise RuntimeError("Run without -O to enable validation.")
    report = json.loads((out / "score.json").read_text())
    verified = []
    for i, (log, slot) in enumerate(zip(report, SLOTS, strict=True), 1):
        s = make(i)
        summary = check_phrase(i, s)
        assert sorted(s.events) == [tuple(event) for event in log["events"]]
        assert s.frames == log["frames"]
        assert s.index == log["index"] == i and s.bpm == log["bpm"]
        assert (
            tuple(
                log[key]
                for key in ("filename", "title", "frames", "bars", "meter", "denominator")
            )
            == slot
        )
        game = decode(out / "music" / s.filename, 3, s.frames)
        mix = decode(out / "FLAC" / f"{i:02} - {s.title}.flac", 2, s.frames)
        assert np.array_equal(game[:, :2] + game[:, 2:], mix)
        assert all(np.any(game[:, k]) for k in range(3))
        assert np.abs(game[:, :2] + game[:, 2:]).max() < 32767
        lufs, peak = measure(mix / 32768)
        assert [lufs, peak] == [log["LUFS"], log["dBTP"]]
        assert abs(lufs + 21.7) < 0.25 and peak <= -4.4
        x = mix.astype(float)
        loss = 10 * np.log10(np.mean(np.mean(x, axis=1) ** 2) / np.mean(x**2))
        assert loss > -1
        verified.append(
            dict(
                title=s.title,
                frames=s.frames,
                **summary,
                LUFS=lufs,
                dBTP=peak,
                mono_delta_db=round(loss, 3),
                loop_step=0,
                sha256_stereo_pcm=hashlib.sha256(
                    mix.astype("<i2").tobytes()
                ).hexdigest(),
            )
        )
        print(
            i,
            s.title,
            summary["bass_beats"],
            lufs,
            peak,
            round(loss, 3),
            "OK",
            flush=True,
        )
    assert len(verified) == 8 and sum(x["frames"] for x in verified) == 14261760
    (out / "master-check.json").write_text(json.dumps(verified, indent=2) + "\n")
