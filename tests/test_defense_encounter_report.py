import json
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from defense_encounter_report import report, captured_events


class DefenseEncounterReport(unittest.TestCase):
    def test_head_event_evidence_preserves_missing_context(self):
        row = dict(run='a', session=1, slot=3, generation=2, seq=1, name='NIGHT1717',
                   kind='player_hurt', local=1, victim=1, attacker=3, hitgroup=1,
                   my_history=0, my_firing=0, my_input=999)
        known = dict(row, seq=2, my_history=1, my_input=123, my_history_age=.025)
        body = dict(known, seq=3, hitgroup=2)
        lines = ['OPP CAP JSON -> ' + json.dumps(item) for item in (row, known, body)]
        result = captured_events(lines, 'NIGHT1717')
        self.assertIsNone(result['head_events'][0]['estimated_context'])
        self.assertEqual(result['head_events'][1]['estimated_context']['my_input'], 123)
        self.assertEqual(result['head_context_counts'],
                         dict(known=1, unknown=1, firing=0, non_firing=1, firing_unknown=0))
        self.assertAlmostEqual(result['head_share_of_hurt_events'], 2 / 3)
        self.assertIsNone(captured_events([], 'NIGHT1717')['head_share_of_hurt_events'])

    def test_known_alias_and_reused_slot_remain_distinct_connections(self):
        base = dict(run='a', session=1, slot=3, generation=2, seq=1, name='darkniger',
                    kind='player_hurt', local=1, victim=1, attacker=3, hitgroup=1)
        second = dict(base, generation=3, name='NIGHT1717')
        unrelated = dict(base, generation=4, name='someone else')
        lines = ['OPP CAP JSON -> ' + json.dumps(row) for row in (base, second, unrelated)]
        result = captured_events(lines, 'NIGHT1717')
        self.assertEqual(result['incoming_hurt_events'], 2)
        self.assertEqual(result['connections'], 2)
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / 'alias.log'
            path.write_text('=== Session 2026-12-10 00:00:00 ===\n'
                            '[00:00:01] HURT BY -> darkniger (#3) | head, 100 dmg\n')
            result = report([path], 'NIGHT1717')
        self.assertEqual(result['sessions'][0]['counts']['head_hurt_events'], 1)

    def test_sessions_and_denominators_stay_separate(self):
        body = ('[00:00:00] COMPITATOR v7.6.1-r12.9.26 -> test\n'
                '[00:00:01] HURT BY    -> NIGHT1717 (#3) | head, 100 dmg | me: air, speed 1200\n'
                '[00:00:01] KILLED BY  -> NIGHT1717 (#3) | headshot\n'
                '[00:00:01] SHOT AT ME -> NIGHT1717 (#3) | hit me | me: air, speed 1200\n')
        with tempfile.TemporaryDirectory() as folder:
            first = Path(folder) / 'first.log'
            copy = Path(folder) / 'copy.log'
            text = '=== Session 2026-12-10 00:00:00 ===\n' + body
            first.write_text(text + '=== Session 2026-12-10 01:00:00 ===\n' + body + 'extra\n')
            copy.write_text(text, encoding='utf-16')
            result = report([first, copy], 'NIGHT1717')
        self.assertEqual(len(result['sessions']), 2)
        first = result['sessions'][0]
        self.assertEqual(first['counts']['head_hurt_events'], 1)
        self.assertEqual(first['counts']['headshot_deaths'], 1)
        self.assertEqual(first['counts']['nearby_shot_bundles'], 1)
        self.assertEqual(len(first['copied_sources']), 1)

    def test_duplicate_conflict_and_missing_history(self):
        row = dict(run='a', session=1, slot=3, generation=2, seq=1, name='NIGHT1717',
                   kind='player_hurt', local=1, victim=1, attacker=3, hitgroup=1, my_history=0)
        lines = lambda rows: ['OPP CAP JSON -> ' + json.dumps(item) for item in rows]
        result = captured_events(lines([row, row]), 'NIGHT1717')
        self.assertEqual(result['incoming_hurt_events'], 1)
        self.assertEqual(result['history_unknown_hurt_events'], 1)
        conflict = captured_events(lines([row, dict(row, hitgroup=2)]), 'NIGHT1717')
        self.assertEqual(conflict['conflicting_event_keys'], 1)
        self.assertEqual(conflict['incoming_hurt_events'], 0)
        self.assertEqual(captured_events(['OPP CAP JSON -> []'], 'NIGHT1717')['invalid_records'], 1)

    def test_outgoing_contacts_do_not_count_as_incoming(self):
        row = dict(run='a', session=1, slot=3, generation=2, seq=1, name='NIGHT1717',
                   kind='player_hurt', local=1, victim=3, attacker=1, hitgroup=1)
        result = captured_events(['OPP CAP JSON -> ' + json.dumps(row)], 'NIGHT1717')
        self.assertEqual(result['incoming_hurt_events'], 0)

    def test_renames_follow_connection_and_reconnect_stays_separate(self):
        base = dict(run='a', session=1, slot=3, generation=2, seq=1, name='NIGHT1717',
                    kind='weapon_fire', local=1, victim=0, attacker=3)
        renamed = dict(base, name='renamed', seq=2, kind='player_hurt', victim=1, hitgroup=1)
        reconnect = dict(renamed, generation=3)
        lines = ['OPP CAP JSON -> ' + json.dumps(row) for row in (base, renamed, reconnect)]
        result = captured_events(lines, 'NIGHT1717')
        self.assertEqual(result['incoming_hurt_events'], 1)
        self.assertEqual(result['unmatched_fire_events'], 1)

    def test_fire_hints_are_past_only_and_connection_scoped(self):
        fire = dict(run='a', session=1, slot=3, generation=2, seq=1, name='NIGHT1717',
                    kind='weapon_fire', local=1, victim=0, attacker=3, latest_fire=8, real=10.)
        hurt = dict(fire, seq=2, kind='player_hurt', victim=1, real=10.1, hitgroup=1)
        rows = [fire, hurt, dict(hurt, seq=3, real=11.), dict(hurt, generation=3)]
        lines = ['OPP CAP JSON -> ' + json.dumps(row) for row in rows]
        result = captured_events(lines, 'NIGHT1717')
        self.assertEqual(result['incoming_hurt_events_with_fire_hint'], 1)
        self.assertEqual(result['incoming_hurt_events_without_fire_hint'], 2)
        backwards = ['OPP CAP JSON -> ' + json.dumps(row) for row in (hurt, fire)]
        self.assertEqual(captured_events(backwards, 'NIGHT1717')['incoming_hurt_events_with_fire_hint'], 0)
