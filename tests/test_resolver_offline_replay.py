import tempfile
import unittest
from pathlib import Path

from resolver_offline_replay import train


def session(timestamp, outcome):
    return (f'=== Session {timestamp} ===\n'
            f'[20:00:00] MY SHOT -> Player (#2) | aim head | resolver angle 45 | {outcome}\n')


class ResolverReplayTests(unittest.TestCase):
    def test_training_uses_each_range_even_with_duplicate_timestamps(self):
        early = '2026-11-24 19:00:00'
        holdout = '2026-11-24 20:00:00'
        content = (session(early, 'HIT head') + session(early, 'MISS (spread)')
                   + session(holdout, 'HIT head') + session(early, 'HIT head'))
        with tempfile.TemporaryDirectory() as folder:
            log = Path(folder) / 'replay.txt'
            log.write_text(content, encoding='utf-8')
            pooled, personal, recent = train(log, holdout)

        self.assertEqual(pooled[45], {'shots': 2, 'hits': 1})
        self.assertEqual(personal['Player'][45], {'shots': 2, 'hits': 1})
        self.assertEqual(recent['Player'][45], {'shots': 1.5, 'hits': 0.5})
