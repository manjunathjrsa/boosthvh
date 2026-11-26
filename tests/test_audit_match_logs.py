import tempfile
import unittest
from pathlib import Path

from audit_match_logs import audit


class MatchLogTests(unittest.TestCase):
    def test_current_and_legacy_feedback_labels(self):
        results = [
            'HIT head, 100 dmg, KILL',
            'MISS (resolver)',
            'UNKNOWN (no matched feedback; command serialized 1)',
            'UNKNOWN (I died before the server ran it; command serialized 1)',
            'UNREGISTERED',
        ]
        header = '=== Session 2026-11-26 22:07:09 ===\n'
        rows = [f'[22:08:16] MY SHOT -> opponent (#1) | aim head | {result} | ping 211 ms\n'
                for result in results]
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / 'match.txt'
            path.write_text(header + ''.join(rows), encoding='utf-8')
            report = audit(path)
        self.assertEqual(report['shot_rows'], 5)
        self.assertNotIn('unclassified', report['shot_outcomes'])
        self.assertEqual(report['shot_outcomes']['HIT head'], 1)
        self.assertEqual(report['shot_outcomes'][results[2]], 1)
        self.assertEqual(report['sessions'][0]['outcomes'], report['shot_outcomes'])


if __name__ == '__main__':
    unittest.main()
