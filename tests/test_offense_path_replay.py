import importlib.util
from pathlib import Path
import unittest

spec = importlib.util.spec_from_file_location("offense_path_replay", Path(__file__).resolve().parents[1] / "tools/offense_path_replay.py")
replay = importlib.util.module_from_spec(spec)
spec.loader.exec_module(replay)


class OffensiveReplay(unittest.TestCase):
    def history(self, after="Kaise"):
        return ("=== Session 2026-12-06 16:00:00 ===\n"
                "SHOT AT ME -> Kaise (#3) | missed\n"
                "PATH SHOT   -> #3 | serial 9 | server 10.5 | real 1.25 | interval 0.01 | latency 0.2 | eye 0 0 64 | dir 1 0 0 | aim 5 0 64 | feet 5 0 0 | lead 0.2 | mode 2 | chance 0.1\n"
                "PREDICT MOTION -> #3 | path recent arc | raw speed 1100, start speed 1200 | turn -180 deg/s | fit samples 8, ready 1, radius 300, radial error 1, phase error 1 deg | fit window 5 | start xy 900 -400\n"
                "PREDICT    -> #3 | speed 1100, turn -180 deg/s\n"
                f"MY SHOT    -> {after} (#3) | aim head | MISS (prediction)\n")

    def test_name_requires_both_adjacent_observations(self):
        row = replay.metadata(self.history())[("2026-12-06 16:00:00", 3, 9, 1.25)]
        self.assertEqual(row["name"], "Kaise")
        other = replay.metadata(self.history("Maxpro"))[("2026-12-06 16:00:00", 3, 9, 1.25)]
        self.assertIsNone(other["name"])

    def test_detailed_start_velocity_is_not_replaced_by_raw_speed(self):
        row = replay.metadata(self.history())[("2026-12-06 16:00:00", 3, 9, 1.25)]
        self.assertEqual(row["speed"], 1200)
        self.assertEqual(row["velocity"], [900, -400])
        self.assertEqual(row["fit"], 5)

    def test_error_metrics_are_position_counts(self):
        report = replay.summarize([{"applied": True, "before": 10., "after": 4.},
                                   {"applied": False, "before": 20., "after": 20.}])
        self.assertEqual(report["within_4_5_xy_after"], 1)
        self.assertEqual(report["cases"], 2)
        self.assertNotIn("head_hit_percentage", report)
