#!/usr/bin/env python3
"""Summarize one physical S1 run (30 three-second drags and 30 inspections).

Reads the frame CSV, trials.csv and metadata.json from one dedicated run.
No labeled trial is treated as warmup. Summary durations are in ms.
"""
import argparse
import csv
import hashlib
import json
import sys
from bisect import bisect_right
from collections import defaultdict
from pathlib import Path
from typing import NamedTuple


class Frame(NamedTuple):
    frame: int
    input_last_ns: int
    begin_ns: int
    presented_ns: int
    drag_id: int
    check_id: int
    check_input_ns: int
    case: int
    first_cx: int
    passed: int
    total: int
    board_visible: int

    def shows_case_five(self):
        return self.board_visible and self.case == self.first_cx == 5 and self.passed == 4 and self.total == 6


class Trial(NamedTuple):
    start_ns: int
    end_ns: int

    @property
    def duration_ns(self):
        return self.end_ns - self.start_ns


def read_frames(path):
    frames = []
    with path.open(newline="", encoding="utf-8") as stream:
        reader = csv.DictReader(stream)
        if reader.fieldnames is None or not set(Frame._fields).issubset(reader.fieldnames):
            raise ValueError("missing frame or input-attribution columns in CSV")
        for row in reader:
            try:
                f = Frame(*(int(row[name]) for name in Frame._fields))
            except (ValueError, TypeError) as exc:
                raise ValueError(f"line {reader.line_num}: missing or noninteger value") from exc
            if (f.frame != len(frames) or f.begin_ns <= 0
                    or frames and f.begin_ns < frames[-1].begin_ns
                    or f.board_visible not in (0, 1)
                    or min(f.drag_id, f.check_id, f.input_last_ns, f.check_input_ns, f.presented_ns) < 0
                    or f.presented_ns and f.presented_ns < f.begin_ns
                    or max(f.input_last_ns, f.check_input_ns) > f.begin_ns
                    or bool(f.input_last_ns) != bool(f.drag_id)
                    or bool(f.check_input_ns) != bool(f.check_id)):
                raise ValueError(f"line {reader.line_num}: inconsistent frame, timestamp or event marker")
            frames.append(f)
    if not frames:
        raise ValueError("empty recording")
    return frames


def stats(durations):
    ordered = sorted(durations)
    if not ordered:
        return {"n": 0}
    # Same order statistic as the Metal timing spike: llround(p*(n-1)).
    result = {"n": len(ordered)}
    for p in (50, 95, 99):
        result[f"p{p}"] = ordered[(p * (len(ordered) - 1) + 50) // 100] / 1_000_000
    result["max"] = ordered[-1] / 1_000_000
    return result


def read_trials(path):
    trials = {"drag": {}, "check": {}}
    previous_end = 0
    with path.open(newline="", encoding="utf-8") as stream:
        reader = csv.DictReader(stream)
        if not {"kind", "id", "start_ns", "end_ns"}.issubset(reader.fieldnames or ()):
            raise ValueError(f"{path}: missing driver trial columns")
        for row in reader:
            kind = row["kind"]
            try:
                number, start, end = (int(row[k]) for k in ("id", "start_ns", "end_ns"))
            except (TypeError, ValueError) as exc:
                raise ValueError(f"{path}:{reader.line_num}: missing or noninteger driver marker") from exc
            if (kind not in trials or number <= 0 or end <= start or start <= 0
                    or number in trials[kind]):
                raise ValueError(f"{path}:{reader.line_num}: invalid or duplicate driver trial")
            if start < previous_end:
                raise ValueError(f"{path}:{reader.line_num}: driver trials overlap or are out of order")
            trials[kind][number] = Trial(start, end)
            previous_end = end
    return trials


def summarize(frames, trials):
    visible = sorted((f for f in frames if f.presented_ns), key=lambda f: f.presented_ns)
    present_times = [f.presented_ns for f in visible]
    drags, checks = defaultdict(list), defaultdict(list)
    for f in frames:
        if f.drag_id:
            drags[f.drag_id].append(f)
        if f.check_id:
            checks[f.check_id].append(f)
    drag_list, intervals, matched = [], [], []
    drag_complete = set(drags) == set(trials["drag"]) == set(range(1, 31))
    for number, motion in sorted(drags.items()):
        paired = [f for f in motion if f.board_visible and f.presented_ns]
        matched.extend(paired)
        span = motion[-1].input_last_ns - motion[0].input_last_ns
        segment = frames[motion[0].frame:motion[-1].frame + 1]
        trial = trials["drag"].get(number)
        duration = trial.duration_ns if trial else 0
        if (not all(f.board_visible for f in segment) or len(paired) != len(motion)
                or span <= 0 or duration < 3_000_000_000):
            drag_complete = False
        # Gaps from unpresented submissions remain in the inter-present interval.
        times = sorted(f.presented_ns for f in segment if f.presented_ns and f.board_visible)
        intervals.extend(b - a for a, b in zip(times, times[1:]))
        drag_list.append({"id": number, "motion_frames": len(motion), "paired_frames": len(paired),
                          "motion_span_ms": span / 1_000_000,
                          "driver_start_ns": trial.start_ns if trial else None,
                          "driver_end_ns": trial.end_ns if trial else None,
                          "driver_duration_ms": duration / 1_000_000 if duration else None})
    drag_latency = stats(f.presented_ns - f.input_last_ns for f in matched)
    drag_status = "INCOMPLETE"
    if drag_complete:
        drag_status = "PASS" if drag_latency["p95"] <= 33 else "FAIL"
    check_list, latencies, dispatch, render = [], [], [], []
    for number, batch in sorted(checks.items()):
        trigger = batch[0].check_input_ns
        if any(f.check_input_ns != trigger for f in batch):
            raise ValueError(f"inspection {number}: inconsistent triggering input")
        start = bisect_right(present_times, trigger)
        prior = visible[start - 1] if start else None
        first = None
        for f in batch:
            # A later manual return to case 5 cannot certify this inspection.
            if not f.shows_case_five():
                break
            if f.presented_ns and (first is None or f.presented_ns < first.presented_ns):
                first = f
        entry = {"id": number, "input_ns": trigger}
        trial = trials["check"].get(number)
        if trial:
            entry.update(driver_start_ns=trial.start_ns, driver_end_ns=trial.end_ns)
        if number not in trials["check"]:
            entry["missing"] = "no matching driver check"
        elif not prior or not prior.board_visible:
            entry["missing"] = "no visible board baseline"
        elif prior.shows_case_five():
            entry["missing"] = "case 5 verdict already displayed before input"
        elif first is None:
            entry["missing"] = "no presented frame showing this inspection's initial counterexample"
        else:
            intervening = visible[start:bisect_right(present_times, first.presented_ns)]
            if any(not f.board_visible for f in intervening):
                entry["missing"] = "board obscured between input and first result"
            elif any(f.shows_case_five() and f.check_id != number for f in intervening):
                entry["missing"] = "an earlier inspection displayed the same verdict before this one"
        if "missing" not in entry:
            latency = first.presented_ns - trigger
            entry.update(frame=first.frame, input_to_present_ms=latency / 1_000_000,
                         input_to_begin_ms=(first.begin_ns - trigger) / 1_000_000,
                         begin_to_present_ms=(first.presented_ns - first.begin_ns) / 1_000_000)
            latencies.append(latency)
            dispatch.append(first.begin_ns - trigger)
            render.append(first.presented_ns - first.begin_ns)
        check_list.append(entry)
    check_latency = stats(latencies)
    check_complete = set(checks) == set(trials["check"]) == set(range(1, 31)) and len(latencies) == 30
    check_status = "PASS" if check_complete else "INCOMPLETE"
    if latencies and max(latencies) > 50_000_000:
        check_status = "FAIL"  # The limit applies to each individual inspection.
    return {
        "expected_trials_per_metric": 30, "submitted_frames": len(frames), "presented_frames": len(visible),
        "drag": {
            "p95_target_ms": 33, "status": drag_status, "complete": drag_complete,
            "driver_trials": len(trials["drag"]),
            "missing_frame_trials": sorted(set(trials["drag"]) - set(drags)),
            "input_to_present_ms": drag_latency,
            "input_to_begin_ms": stats(f.begin_ns - f.input_last_ns for f in matched),
            "begin_to_present_ms": stats(f.presented_ns - f.begin_ns for f in matched),
            "present_interval_ms": stats(intervals), "trials": drag_list,
        },
        "first_counterexample": {
            "each_trial_target_ms": 50, "status": check_status, "complete": check_complete,
            "driver_trials": len(trials["check"]), "missing_frame_trials": sorted(set(trials["check"]) - set(checks)),
            "input_to_present_ms": check_latency, "input_to_begin_ms": stats(dispatch),
            "begin_to_present_ms": stats(render), "trials": check_list,
        },
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("csv", type=Path, help="one workbench frame CSV from a single run")
    parser.add_argument("--trials", type=Path, help="driver trial log (default: trials.csv beside frame CSV)")
    args = parser.parse_args()
    try:
        trials_path = args.trials or args.csv.with_name("trials.csv")
        with args.csv.with_name("metadata.json").open(encoding="utf-8") as stream:
            metadata = json.load(stream)
        if not isinstance(metadata, dict):
            raise ValueError("invalid driver metadata")
        if metadata.get("completed") is True:
            # Driver uptime and SDL ticks have different origins. Bind both raw
            # logs to the completed run instead of comparing their absolute clocks.
            for path, field in ((args.csv, "framesSHA256"), (trials_path, "trialsSHA256")):
                digest = hashlib.sha256()
                with path.open("rb") as stream:
                    for chunk in iter(lambda: stream.read(1024 * 1024), b""):
                        digest.update(chunk)
                if metadata.get(field) != digest.hexdigest():
                    raise ValueError(f"{path}: raw log SHA-256 does not match completed run metadata")
        report = summarize(read_frames(args.csv), read_trials(trials_path))
        mode_hz = metadata.get("displayModeHz")
        if not isinstance(mode_hz, (float, int)):
            raise ValueError("missing display mode in driver metadata")
        # Some variable-refresh modes expose no fixed rate. In that case the
        # screen's maximum alone cannot establish the cadence during this run.
        median_ms = report["drag"]["present_interval_ms"].get("p50", 0)
        observed_hz = 1000 / median_ms if median_ms else None
        confirmed = (119 < mode_hz < 121 or
                     mode_hz == 0 and metadata.get("displayMaximumHz") == 120
                     and observed_hz is not None and 119 < observed_hz < 121)
        report["setup"] = {
            "metadata": metadata,
            "median_drag_present_hz": observed_hz,
            "confirmed_120_hz": confirmed,
        }
        statuses = (report["drag"]["status"], report["first_counterexample"]["status"])
        if metadata.get("completed") is not True or not confirmed:
            report["status"] = "INCOMPLETE"
        elif "FAIL" in statuses:
            report["status"] = "FAIL"
        else:
            report["status"] = "INCOMPLETE" if "INCOMPLETE" in statuses else "PASS"
    except (ValueError, OSError, csv.Error) as exc:
        parser.exit(2, f"{args.csv}: {exc}\n")
    print(json.dumps(report, indent=2))
    return 0 if report["status"] == "PASS" else 1


if __name__ == "__main__":
    sys.exit(main())
