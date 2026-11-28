import tempfile
from pathlib import Path
import unittest

from kaise_offline_simulation import review


HEADER = '==== Session 2026-11-21 21:37:48 ====\n'
SHOT = '[21:38:25] MY SHOT -> Kaise (#2) | aim head | HIT chest, 31 dmg | EXTRAPOLATED 200 ms, no record\n'
CHECK = ('[21:40:10] PREDICT CHECK -> #2 | predicted 3, real 3 | his feet were 6 units off '
         '(along his motion -6, sideways -1, up +1) | bullet passed 3 units from his real spot, '
         '60 above his feet (aimed at 62)\n')


class OpponentEncounterTests(unittest.TestCase):
    def audit(self, text, **kwargs):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / 'encounter.txt'
            path.write_bytes(text.encode('utf-8'))
            return review(path, **kwargs)

    def test_feedback_after_last_named_death_is_kept_with_physical_lines(self):
        text = HEADER + SHOT + '[21:40:10] KILLED BY -> Kaise (#2) | angle 90 | headshot\n' + CHECK
        result = self.audit(text.replace('\n', '\r\n'))
        self.assertEqual(result['prediction']['checks'], 1)
        self.assertEqual(result['prediction_rows'][0]['line'], 4)
        self.assertEqual(result['event_evidence'][0]['line'], 2)
        self.assertEqual(result['recorded_kills'], 0)
        self.assertEqual(result['deaths']['head'], 1)

    def test_exact_alias_and_reused_slot_exclude_ambiguous_diagnostics(self):
        text = HEADER + SHOT + SHOT.replace('Kaise', 'notKaise') + CHECK
        result = self.audit(text)
        self.assertEqual(result['outcomes']['body'], 1)
        self.assertEqual(result['ambiguous_slots'], [2])
        self.assertEqual(result['prediction']['checks'], 0)
        self.assertEqual(result['skipped_ambiguous_prediction_checks'], 1)

    def test_fast_cohort_requires_actual_speed_and_has_separate_denominator(self):
        incoming = ('[21:38:25] SHOT AT ME -> Kaise (#2) | {result} | my anti-aim angle when he fired 90.0 '
                    '| me: air, speed {speed}, in air, last packet choked 4 and moved 8 units (lagcomp intact)\n')
        text = HEADER + SHOT + incoming.format(result='hit me', speed=2)
        text += incoming.format(result='missed by 3 units', speed=939)
        text += incoming.format(result='missed by 3 units', speed=940)
        result = self.audit(text)['incoming_observed_shots']
        self.assertEqual(result['air_intact']['total'], 3)
        self.assertEqual(result['air_intact']['hit'], 1)
        self.assertEqual(result['speed_940_plus_intact']['total'], 1)
        self.assertEqual(result['speed_940_plus_intact']['hit'], 0)

    def test_session_selection_never_combines_builds_implicitly(self):
        text = HEADER + SHOT + CHECK + HEADER.replace('21:37:48', '22:37:48') + SHOT
        with self.assertRaises(ValueError):
            self.audit(text)
        result = self.audit(text, session='2026-11-21 22:37:48')
        self.assertEqual(result['outcomes']['body'], 1)
        self.assertEqual(result['prediction']['checks'], 0)
        self.assertEqual(result['prediction']['feet_error_units']['median'], None)

    def test_unknown_is_not_miss_and_newest_record_is_not_older_backtrack(self):
        unknown = SHOT.replace('HIT chest, 31 dmg', 'UNREGISTERED (no impact)')
        record = SHOT.replace('HIT chest, 31 dmg', 'HIT head, 100 dmg, KILL').replace('EXTRAPOLATED 200 ms, no record', 'lag record 0 back')
        result = self.audit(HEADER + unknown + record)
        self.assertEqual(result['outcomes'], {'head': 1, 'body': 0, 'miss': 0, 'unknown': 1})
        self.assertEqual(result['recorded_kills'], 1)
        self.assertEqual(result['explicit_older_record_shots'], 0)
        self.assertEqual(result['by_path']['record']['head'], 1)

    def test_absent_exact_alias_fails_instead_of_reporting_zero_performance(self):
        with self.assertRaises(ValueError):
            self.audit(HEADER + SHOT.replace('Kaise', 'notKaise'))


if __name__ == '__main__':
    unittest.main()
