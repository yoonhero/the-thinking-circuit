#!/usr/bin/env python3
"""Latency analyzer regressions using synthetic logs only; no window or input."""
import csv
import hashlib
import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

import summarize_latency as latency


def fixture(drag_ms=20, check_ms=30):
    frames, trials = [], []
    sdl_time, driver_time = 10_000_000_000, 7_000_000_000_000

    def frame(begin, presented, *, motion=0, drag=0, check=0, trigger=0, case=1, passed=0):
        frames.append(latency.Frame(len(frames), motion, begin, presented, drag, check, trigger,
                                    case, 5 if passed else 0, passed, 6, 1))

    # Deliberately different clock origins: driver uptime is not SDL-relative time.
    frame(sdl_time - 10_000_000, sdl_time - 2_000_000)
    for number in range(1, 31):
        for step in range(360):
            event = sdl_time + step * 8_333_333
            frame(event + 1_000_000, event + drag_ms * 1_000_000, motion=event, drag=number)
        trials.append(("drag", number, driver_time, driver_time + 3_000_000_000))
        sdl_time += 3_200_000_000
        driver_time += 3_200_000_000
    previous_trigger = 0
    for number in range(1, 31):
        # Return to case 1 before each new inspection, retaining the old inspection marker.
        frame(sdl_time, sdl_time + 1_000_000, check=number - 1, trigger=previous_trigger)
        trigger = sdl_time + 30_000_000
        frame(trigger + 2_000_000, trigger + check_ms * 1_000_000,
              check=number, trigger=trigger, case=5, passed=4)
        trials.append(("check", number, driver_time, driver_time + 55_000_000))
        previous_trigger = trigger
        sdl_time += 700_000_000
        driver_time += 700_000_000
    return frames, trials


class LatencySummaryTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.frames, cls.trials = fixture()

    def setUp(self):
        self.temp = tempfile.TemporaryDirectory(prefix="nnc-latency-test-")
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.frames_path = self.root / "frames.csv"
        self.trials_path = self.root / "trials.csv"
        self.metadata_path = self.root / "metadata.json"

    def write_logs(self, frames=None, trials=None, completed=True):
        with self.frames_path.open("w", newline="", encoding="utf-8") as stream:
            writer = csv.writer(stream)
            writer.writerow(latency.Frame._fields)
            writer.writerows(self.frames if frames is None else frames)
        self.write_trials(self.trials if trials is None else trials)
        self.write_metadata(completed)

    def write_trials(self, trials):
        with self.trials_path.open("w", newline="", encoding="utf-8") as stream:
            writer = csv.writer(stream)
            writer.writerow(("kind", "id", "start_ns", "end_ns"))
            writer.writerows(trials)

    def write_metadata(self, completed=True):
        metadata = {"completed": completed, "displayModeHz": 120, "displayMaximumHz": 120}
        if completed:
            for path, key in ((self.frames_path, "framesSHA256"), (self.trials_path, "trialsSHA256")):
                metadata[key] = hashlib.sha256(path.read_bytes()).hexdigest()
        self.metadata_path.write_text(json.dumps(metadata), encoding="utf-8")

    def run_cli(self):
        return subprocess.run([sys.executable, str(Path(latency.__file__)), str(self.frames_path)],
                              capture_output=True, text=True, check=False)

    def test_complete_independent_clocks_pass_and_preserve_trial_bounds(self):
        self.write_logs()
        result = self.run_cli()
        self.assertEqual(result.returncode, 0, result.stderr)
        report = json.loads(result.stdout)
        self.assertEqual(report["status"], "PASS")
        self.assertEqual(report["drag"]["input_to_present_ms"]["p95"], 20)
        self.assertEqual(report["first_counterexample"]["input_to_present_ms"]["max"], 30)
        for section, kind in (("drag", "drag"), ("first_counterexample", "check")):
            original = next(row for row in self.trials if row[:2] == (kind, 1))
            actual = report[section]["trials"][0]
            self.assertEqual((actual["driver_start_ns"], actual["driver_end_ns"]), original[2:])

    def test_inclusive_limits_pass(self):
        self.write_logs(*fixture(drag_ms=33, check_ms=50))
        result = self.run_cli()
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(json.loads(result.stdout)["status"], "PASS")

    def test_over_limit_fails(self):
        for drag_ms, check_ms, metric in ((34, 30, "drag"), (20, 51, "first_counterexample")):
            with self.subTest(metric=metric):
                self.write_logs(*fixture(drag_ms, check_ms))
                result = self.run_cli()
                self.assertEqual(result.returncode, 1, result.stderr)
                report = json.loads(result.stdout)
                self.assertEqual(report["status"], "FAIL")
                self.assertEqual(report[metric]["status"], "FAIL")

    def test_overlapping_or_out_of_order_driver_trials_are_rejected(self):
        for index, replacement in ((1, ("drag", 2, self.trials[0][2], self.trials[0][3])),
                                   (30, ("check", 1, 1, 55_000_001))):
            with self.subTest(index=index):
                trials = list(self.trials)
                trials[index] = replacement
                self.write_logs(trials=trials)
                result = self.run_cli()
                self.assertEqual(result.returncode, 2)
                self.assertIn("overlap or are out of order", result.stderr)

    def test_zero_or_negative_driver_duration_is_rejected(self):
        for duration in (0, -1):
            with self.subTest(duration=duration):
                trials = list(self.trials)
                kind, number, start, _ = trials[0]
                trials[0] = (kind, number, start, start + duration)
                self.write_logs(trials=trials)
                result = self.run_cli()
                self.assertEqual(result.returncode, 2)
                self.assertIn("invalid or duplicate driver trial", result.stderr)

    def test_replaced_raw_log_is_rejected_even_when_still_valid_csv(self):
        for filename in ("frames.csv", "trials.csv"):
            with self.subTest(filename=filename):
                self.write_logs()
                # Both replacements remain valid measurements in isolation.
                if filename == "frames.csv":
                    changed = list(self.frames)
                    changed[1] = changed[1]._replace(presented_ns=changed[1].presented_ns + 1)
                    with self.frames_path.open("w", newline="", encoding="utf-8") as stream:
                        writer = csv.writer(stream)
                        writer.writerow(latency.Frame._fields)
                        writer.writerows(changed)
                else:
                    changed = [(kind, number, start + 1, end + 1)
                               for kind, number, start, end in self.trials]
                    self.write_trials(changed)
                result = self.run_cli()
                self.assertEqual(result.returncode, 2)
                self.assertIn("SHA-256 does not match completed run metadata", result.stderr)

    def test_completed_run_requires_both_raw_hashes(self):
        self.write_logs()
        for key in ("framesSHA256", "trialsSHA256"):
            with self.subTest(key=key):
                self.write_metadata()
                metadata = json.loads(self.metadata_path.read_text(encoding="utf-8"))
                del metadata[key]
                self.metadata_path.write_text(json.dumps(metadata), encoding="utf-8")
                result = self.run_cli()
                self.assertEqual(result.returncode, 2)
                self.assertIn("SHA-256 does not match completed run metadata", result.stderr)

    def test_incomplete_run_needs_no_final_hashes_and_cannot_pass(self):
        self.write_logs(completed=False)
        result = self.run_cli()
        self.assertEqual(result.returncode, 1, result.stderr)
        self.assertEqual(json.loads(result.stdout)["status"], "INCOMPLETE")

    def test_missing_result_or_short_drag_cannot_pass(self):
        missing = [f for f in self.frames if f.check_id != 30]
        for frames, trials in ((missing, self.trials),
                               (self.frames, [(kind, number, start,
                                               end - 1 if (kind, number) == ("drag", 1) else end)
                                              for kind, number, start, end in self.trials])):
            with self.subTest(missing_result=frames is missing):
                self.write_logs(frames, trials)
                result = self.run_cli()
                self.assertEqual(result.returncode, 1, result.stderr)
                self.assertEqual(json.loads(result.stdout)["status"], "INCOMPLETE")

    def test_negative_frame_latency_is_rejected(self):
        frames = list(self.frames)
        frames[1] = frames[1]._replace(presented_ns=frames[1].begin_ns - 1)
        self.write_logs(frames)
        result = self.run_cli()
        self.assertEqual(result.returncode, 2)
        self.assertIn("inconsistent frame, timestamp or event marker", result.stderr)


if __name__ == "__main__":
    unittest.main()
