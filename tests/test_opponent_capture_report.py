import importlib.util
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
spec = importlib.util.spec_from_file_location("opponent_capture_report", Path(__file__).resolve().parents[1] / "tools/opponent_capture_report.py")
capture = importlib.util.module_from_spec(spec)
spec.loader.exec_module(capture)


class OpponentReport(unittest.TestCase):
    def test_known_alias_keeps_connection_generations(self):
        row = dict(run='a', session=1, slot=3, generation=2, name='darkniger',
                   kind='snapshot', real=10., seq=1, pitch=90., yaw=0.)
        result = capture.summarize([row, dict(row, generation=3, name='NIGHT1717'),
                                    dict(row, generation=4, name='unrelated')], 'NIGHT1717')
        self.assertEqual(result['connections'], 2)
        self.assertEqual(result['snapshots'], 2)

    def row(self, kind, **values):
        return dict(run="a", session=1, slot=3, generation=2, name="Maxpro", kind=kind,
                    real=10., seq=1, **values)

    def test_rename_and_reconnect_do_not_mix(self):
        first = self.row("snapshot", pitch=180.09, yaw=225., sim_gap_ticks=4)
        renamed = dict(first, name="99", real=10.1, seq=2)
        unrelated = dict(first, generation=3, name="unrelated")
        report = capture.summarize([first, renamed, unrelated])
        self.assertEqual(report["snapshots"], 2)
        self.assertEqual(report["aliases"], ["99", "Maxpro"])
        self.assertFalse(report["opponent_resolver_internals_known"])

    def test_correct_head_share_denominator_and_direction(self):
        head = self.row("player_hurt", attacker=3, victim=1, local=1, hitgroup=1, my_history=0)
        body = dict(head, seq=2, hitgroup=2)
        outgoing = dict(head, seq=3, attacker=1, victim=3)
        fires = [dict(self.row("weapon_fire"), seq=10 + i) for i in range(20)]
        report = capture.summarize([head, body, outgoing, *fires])
        self.assertEqual(report["incoming"]["head_share_of_hurt_events_percent"], 50)
        self.assertEqual(report["outgoing"]["head_hurt_events"], 1)
        self.assertEqual(report["all_observed_weapon_fire_events"], 20)

    def test_reconstructed_ray_and_preceding_snapshot_only(self):
        snapshot = self.row("snapshot", pitch=90., yaw=180.)
        future = dict(snapshot, real=10.02, seq=2, pitch=-90.)
        event = dict(self.row("weapon_fire"), real=10.01)
        impact = self.row("bullet_impact", impact_valid=1, eye_valid=1, impact=[10, 10, 60],
                          eye_estimate=[0, 0, 60], latest_fire=1, fire_age=.01)
        report = capture.summarize([snapshot, future, event, impact])
        self.assertEqual(report["preceding_snapshot_fire_pairs"][0]["pitch"], 90.)
        self.assertAlmostEqual(report["impact_ray_estimates"][0]["yaw_estimate"], 45.)

    def test_utf16_and_truncated_record(self):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "log.txt"
            path.write_text('[00:00:00] OPP CAP JSON -> {"kind":"snapshot","run":"a","session":1,"slot":3,"generation":1,"real":1}\nOPP CAP JSON -> {"kind":', encoding="utf-16")
            rows, rejected = capture.read_records(path)
            self.assertEqual(len(rows), 1)
            self.assertEqual(rejected, 1)

    def test_same_frame_future_snapshot_is_excluded(self):
        before = self.row('snapshot', pitch=90., yaw=180.)
        fire = self.row('weapon_fire')
        after = dict(before, seq=2, pitch=-90.)
        result = capture.summarize([before, fire, after])
        self.assertEqual(result['preceding_snapshot_fire_pairs'][0]['pitch'], 90.)
        self.assertEqual(capture.summarize([fire, after])['preceding_snapshot_fire_pairs'], [])
