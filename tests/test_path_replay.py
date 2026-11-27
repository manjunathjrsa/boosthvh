import tempfile
import unittest
from pathlib import Path
from path_replay import load


def update(seq, sim, real, x):
    return f'PATH UPDATE -> #2 | seq {seq} | sim {sim} | real {real} | ticks 1 | pos {x} 0 0 | ground 0 | break 1\n'


def shot(serial, server, real):
    return f'PATH SHOT   -> #2 | serial {serial} | server {server} | real {real} | interval 0.01 | latency 0.2 | eye 0 0 0 | dir 1 0 0 | aim 1 0 0 | feet 1 0 0 | lead 0.1 | mode 2 | chance 0.1\n'


class ReplayTests(unittest.TestCase):
    def replay(self, content):
        with tempfile.TemporaryDirectory() as folder:
            p = Path(folder) / 'log.txt'
            p.write_text('=== Session 2026-11-23 22:00:00 ===\n' + content)
            return load([p])

    def test_sequence_reset_does_not_reuse_old_life(self):
        rows = self.replay(update(100, 10, 1, 900) + shot(1, 10.5, 1.1)
                           + update(1, 20, 2, 50) + shot(2, 20.5, 2.1) + update(2, 21, 3, 60))
        self.assertEqual([s['serial'] for s in rows], [2])
        self.assertEqual(rows[0]['history'][-1]['pos'], [50, 0, 0])
        self.assertEqual(rows[0]['truth'], [50, 0, 0])

    def test_missing_update_cannot_supply_truth(self):
        self.assertEqual(self.replay(update(1, 10, 1, 10) + shot(1, 10.5, 1.1)
                                     + update(3, 11, 2, 30)), [])

    def test_explicit_reset_invalidates_pending(self):
        self.assertEqual(self.replay(update(1, 10, 1, 10) + shot(1, 10.5, 1.1)
                                     + 'PATH RESET -> #2\n' + update(2, 11, 2, 20)), [])

    def test_no_future_history_leak(self):
        rows = self.replay(update(1, 10, 1, 10) + shot(1, 10.5, 1.1) + update(2, 11, 2, 20))
        self.assertEqual(len(rows[0]['history']), 1)

    def test_feedback_is_available_only_at_the_grading_update(self):
        rows = self.replay(update(1, 10, 1, 10) + shot(1, 10.5, 1.1)
                           + update(2, 10.3, 1.2, 20) + update(3, 10.7, 1.4, 30))
        self.assertEqual(rows[0]['packet_count'], 1)
        self.assertEqual(rows[0]['grade_real'], 1.4)
        self.assertEqual(len(rows[0]['history']), 1)

    def test_zero_packet_feedback_has_no_fabricated_update(self):
        rows = self.replay(update(1, 10, 1, 10) + shot(1, 10.5, 1.1) + update(2, 11, 1.3, 20))
        self.assertEqual(rows[0]['packet_count'], 0)
        self.assertEqual(rows[0]['grade_real'], 1.3)


if __name__ == '__main__':
    unittest.main()
