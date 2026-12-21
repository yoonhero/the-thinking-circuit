"""Create editable MIDI sketches of every onset. PCM synthesis stays in board.py.
Repeated same-key notes stop at retrigger. Every written onset is retained.
"""

import json
from collections import defaultdict

import mido as m
from board import SLOTS, SR
from score import make

PPQ = 960
GM = {
    "snap": 11,
    "whizz": 78,
    "pin": 10,
    "clip": 12,
    "reed": 71,
    "elastic": 45,
    "airpipe": 77,
    "spring": 60,
    "tension": 28,
    "glide": 80,
    "carriage": 13,
    "slip": 26,
    "chop": 28,
    "mute": 28,
    "wire": 24,
    "pulse": 81,
    "shard": 10,
    "key": 4,
    "switch": 80,
    "thumb": 33,
    "round": 32,
    "bass": 33,
}
MARKERS = [
    [
        (0, "Open pairs"),
        (8, "Inspection answer"),
        (16, "Across the gap"),
        (24, "Return"),
    ],
    [(0, "1 2 3 4"), (8, "Short response"), (16, "Lift")],
    [(0, "4 3 2 1"), (4, "Rest"), (5, "Reply"), (12, "Down, up, equal")],
    [(0, "Threshold"), (7, "Closed"), (8, "Longer breath"), (12, "Return")],
    [(0, "Two bars"), (2, "Down two"), (8, "Keys"), (12, "Offset again")],
    [(0, "Statement"), (1, "Stretch x 1.5"), (8, "Tab"), (12, "Stretch again")],
    [(0, "Two inputs"), (2, "Equal"), (8, "Three inputs"), (14, "Title pairs")],
    [
        (0, "One hot"),
        (4, "Trade voices"),
        (8, "Half-time"),
        (12, "Title"),
        (14, "Sorted"),
    ],
]


def export(s, path, markers):
    """Write each voice with note-on times and named quarter or eighth-note cues."""
    length = s.bars * s.meter * PPQ * 4 // s.denom

    def tick(frame, last=length, n=s.frames):
        return round(frame * last / n)

    mf = m.MidiFile(type=1, ticks_per_beat=PPQ)
    time = mf.add_track(s.title)
    tempo = m.bpm2tempo(s.bpm)
    time.append(m.MetaMessage("set_tempo", tempo=tempo))
    time.append(
        m.MetaMessage(
            "time_signature",
            numerator=s.meter,
            denominator=s.denom,
            clocks_per_click=36 if s.denom == 8 else 24,
        )
    )
    pos = 0
    for beat, title in markers:
        start = round(beat * length / (s.meter * s.bars))
        time.append(m.MetaMessage("marker", text=title, time=start - pos))
        pos = start
    time.append(m.MetaMessage("end_of_track", time=length - pos))
    grouped = defaultdict(dict)
    for t, v, n, f, w, role, pan in sorted(s.events):
        name = (role, "kit" if role == "drums" else v)
        notes = grouped[name]
        loc = (tick(t), n)
        duration = max(tick(t) + 1, tick(t + f))
        assert loc not in notes
        notes[loc] = (duration, w, pan)
    channels = iter(c for c in range(16) if c != 9)
    roles = ["lead", "bass", "answer", "chord", "drums"]
    hits = 0
    for (role, voice), notes in sorted(
        grouped.items(), key=lambda r: (roles.index(r[0][0]), r[0][1])
    ):
        ch = 9 if role == "drums" else next(channels)
        tr = mf.add_track(role + " / " + voice)
        if ch != 9:
            tr.append(m.Message("program_change", channel=ch, program=GM[voice]))
            pan = sum(x[2] for x in notes.values()) / len(notes)
            tr.append(
                m.Message(
                    "control_change",
                    channel=ch,
                    control=10,
                    value=round(64 + 60 * pan),
                )
            )
        rows = []
        limit = defaultdict(lambda last=length: last)
        for (at, key), (end, weight, _) in sorted(notes.items(), reverse=True):
            end = min(end, limit[key])
            assert at < end
            limit[key] = at
            velocity = max(1, min(123, round(120 * weight**0.67)))
            hits += 1
            rows += [(at, 1, key, velocity), (end, 0, key, 0)]
        pos = 0
        for start, on, key, value in sorted(rows):
            tr.append(
                m.Message(
                    "note_on" if on else "note_off",
                    note=key,
                    velocity=value,
                    time=start - pos,
                    channel=ch,
                )
            )
            pos = start
        tr.append(m.MetaMessage("end_of_track", time=length - pos))
    mf.save(path)
    back = m.MidiFile(path)
    assert abs(back.length - s.frames / SR) < 0.00008, (s.title, back.length)
    reread = 0
    for track in back.tracks:
        assert sum(e.time for e in track) == length
        held = set()
        for ev in track:
            if ev.type == "note_on":
                assert ev.note not in held
                held.add(ev.note)
                reread += 1
            elif ev.type == "note_off":
                held.remove(ev.note)
        assert not held
    assert hits == reread == len(s.events)
    return {
        "title": s.title,
        "frames": s.frames,
        "tracks": len(back.tracks),
        "events": len(s.events),
        "midi_notes": hits,
        "merged_drum_accents": len(s.events) - hits,
        "delta_us": round(1e6 * (back.length - s.frames / SR), 3),
    }


def write(out):
    out.mkdir(exist_ok=True, parents=True)
    report = []
    for i in range(1, len(SLOTS) + 1):
        s = make(i)
        row = export(
            s,
            out / f"{i:02} - {s.title}.mid",
            [(bar * s.meter, name) for bar, name in MARKERS[i - 1]],
        )
        print(i, s.title, row["tracks"], row["midi_notes"], row["delta_us"], flush=True)
        report.append(row)
    (out.parent / "midi-check.json").write_text(json.dumps(report, indent=2) + "\n")
