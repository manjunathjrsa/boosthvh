import tempfile
from pathlib import Path
import unittest
from combat_v25_replay import canonical_sessions

class CanonicalSessionTests(unittest.TestCase):
    def test_longest_copy_once_and_chronological(self):
        with tempfile.TemporaryDirectory() as root:
            a, b = Path(root)/'a.txt', Path(root)/'b.txt'
            head = '==== Session 2026-11-26 23:32:56 ====\n'
            a.write_text(head + 'first\n')
            b.write_text('==== Session 2026-11-25 20:00:00 ====\nearlier\n' + head + 'first\nlast\n')
            sessions, copies, _ = canonical_sessions([a, b])
            self.assertEqual(list(sessions), ['2026-11-25 20:00:00', '2026-11-26 23:32:56'])
            self.assertEqual(len(sessions['2026-11-26 23:32:56']), 3)
            self.assertEqual(copies['2026-11-26 23:32:56'], 2)
