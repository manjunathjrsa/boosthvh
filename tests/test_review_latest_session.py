import tempfile
from pathlib import Path
import unittest
from review_latest_session import review


class LatestSessionReviewTests(unittest.TestCase):
    def test_only_latest_session_and_no_duplicated_damage(self):
        text = '''==== Session 2026-11-26 23:32:56 ====
[23:34:29] MY SHOT -> old (#1) | aim head | HIT head, 100 dmg
==== Session 2026-11-27 15:10:28 ====
[15:12:29] MY SHOT -> new (#2) | aim head | HIT chest, 19 dmg
[15:12:29] MY SHOT -> new (#2) | aim head | MISS (record timing)
[15:12:29] MY SHOT -> new (#2) | aim head | UNKNOWN (no matched feedback; command serialized 1)
[15:12:29] KILLED BY -> new (#2) | body
[15:12:29] HURT BY -> new (#2) | chest, 19 dmg
[15:12:29] DEFENSE FEEDBACK -> #2 | head 0 fatal 0 damage 19 | body damage counts 0
[15:12:29] COMBAT PLANNER -> prepared 29 reused 0 | defense complete 3 budget/state fallback 4 | world traces 12 cache hits 0
[15:12:29] ANIMATION WORK -> record bone calls 30 failures 0 | deferred new updates 0 | maintenance avg/max 0.30/1.20 ms
'''
        with tempfile.TemporaryDirectory() as folder:
            p = Path(folder)/'log.txt'; p.write_text(text)
            result = review(p)
        self.assertEqual(result['shot_outcomes'], {'head': 0, 'body': 1, 'miss': 1, 'unknown': 1})
        self.assertEqual(result['nonfatal_body_health_damage_ignored_by_defense'], 19)
        self.assertEqual(result['planner_windows_total']['prepared'], 29)
        self.assertEqual(result['deaths']['body_deaths'], 1)
        self.assertEqual(result['maximum_record_maintenance_ms'], 1.2)

    def test_planner_breakdown_fields_are_summed_when_present(self):
        text = '''==== Session 2026-11-27 18:00:00 ====
[18:00:10] COMBAT PLANNER -> prepared 12 reused 3 | fire scans offered a prepared point 5, stale 1, failed current check 1 | defense complete 40 budget/state fallback 160 (no threat 150, budget 6, state 4) | world traces 900 cache hits 1
[18:00:20] COMBAT PLANNER -> prepared 8 reused 1 | fire scans offered a prepared point 2, stale 1, failed current check 0 | defense complete 10 budget/state fallback 20 (no threat 12, budget 5, state 3) | world traces 100 cache hits 0
[18:00:30] COMBAT PLANNER -> prepared 1 reused 0 | defense complete 2 budget/state fallback 3 | world traces 4 cache hits 0
'''
        with tempfile.TemporaryDirectory() as folder:
            p = Path(folder)/'log.txt'; p.write_text(text)
            result = review(p)
        planner = result['planner_windows_total']
        self.assertEqual(planner['prepared'], 21)
        self.assertEqual(planner['defense_fallback'], 183)
        self.assertEqual(planner['fire_scans_offered_prepared'], 7)
        self.assertEqual(planner['prepared_stale'], 2)
        self.assertEqual(planner['prepared_failed_check'], 1)
        self.assertEqual(planner['defense_no_threat'], 162)
        self.assertEqual(planner['defense_budget'], 11)
        self.assertEqual(planner['defense_state'], 7)
        self.assertEqual(planner['trace_cache_hits'], 1)  # older logs still carry the removed cache's hits

    def test_v7_6_33_fields(self):
        text = '''==== Session 2026-11-28 18:00:00 ====
[18:00:10] COMBAT PLANNER -> prepared 3 reused 1 | fire scans offered a prepared point 1, stale 0, failed current check 0 | defense complete 4 budget/state fallback 2 (no threat 1, budget 1, state 0) | world traces 50 | cooperative prepare/defense budgets .35/.60 ms
[18:00:11] MY SHOT    -> reed (#3) | aim head | resolver angle none | HIT head, 100 dmg | his choke 21, moved 178 units (his lagcomp BROKEN), EXTRAPOLATED 0 ms (velocity 1.00), no record | serial 1
[18:00:11] MY SHOT    -> reed (#3) | aim head | resolver angle none | MISS (prediction) | his choke 21, moved 178 units (his lagcomp BROKEN), EXTRAPOLATED 220 ms (velocity 1.00), no record | serial 2
[18:00:12] PREDICT CHECK -> #3 | his packets before my shot ran: predicted 1, real 2 | his feet were 37 units off | so far 1 checks | serial 2 | arrival shift +0, next +0 (1 graded shots, log-score lead 0.0)
[18:00:13] PREDICT CHECK -> #3 | his packets before my shot ran: predicted 2, real 2 | his feet were 3 units off | so far 2 checks | serial 5 | arrival shift +2, next +2 (4 graded shots, log-score lead 1.5)
[18:00:14] SHIFT COMBAT -> session 2 shift 5 | extra 2 of charge 21 | combat cap 2 ceiling 21 clean 0 | idle-verified 21 | charge held 4.00 s | choked 0
[18:00:15] SHIFT OBSERVED -> shift 5 | stage 21 | clean trials 3 | observed cap 21 | prediction-consistent observation; weapon outcome separate | combat burst, combat cap 4 ceiling 21
[18:00:16] SHIFT MOVEMENT -> session 2 shift 6 | position/velocity corrected on its acknowledgement | 1 of the last 3 checked shifts | not counted as clean; shifting continues
[18:00:17] SPIKE      -> frame took 77 ms | during connection or level change | cheat this tick: Copy_Command 0.00 ms
[18:00:18] SPIKE      -> frame took 56 ms | cheat this tick: Copy_Command 0.26 ms
'''
        with tempfile.TemporaryDirectory() as folder:
            p = Path(folder)/'log.txt'; p.write_text(text)
            result = review(p)
        self.assertEqual(result['planner_windows_total']['world_traces'], 50)
        self.assertNotIn('trace_cache_hits', result['planner_windows_total'])
        self.assertEqual(result['forecast']['extrapolated_shots'], 2)
        self.assertEqual(result['forecast']['extrapolated_head_hits'], 1)
        self.assertEqual(result['forecast']['extrapolated_zero_lead_shots'], 1)
        self.assertEqual(result['forecast']['checks'], 2)
        self.assertEqual(result['forecast']['packet_count_right'], 1)
        self.assertEqual(result['forecast']['packet_count_under'], 1)
        self.assertEqual(result['forecast']['checks_with_shift_2'], 1)
        self.assertEqual(result['shift_events']['combat'], 1)
        self.assertEqual(result['shift_events']['movement'], 1)
        self.assertEqual(result['shift_events']['clean_combat_bursts'], 1)
        self.assertEqual(result['frame_spikes'], {'transition': 1, 'gameplay': 1})

    def test_client_yaw_agreement_is_reported_without_server_claim(self):
        text = '''==== Session 2026-11-27 15:10:28 ====
[15:12:29] DEFENSE PROFILE -> #2 | profile mass 1.00 | historical family 11 arm 1 | animation estimate valid 1 desired 179.0 modeled -179.0 | head 1 fatal 1
[15:12:30] DEFENSE PROFILE -> #2 | profile mass 1.00 | historical family 11 arm 2 | animation estimate valid 1 desired 50.0 modeled 80.0 | head 1 fatal 1
[15:12:31] DEFENSE PROFILE -> #2 | profile mass 0.20 | historical family 11 arm 0 | animation estimate valid 1 desired 50.0 modeled 50.0 | head 1 fatal 1
[15:12:32] DEFENSE PROFILE -> #2 | profile mass 1.00 | historical family 0 arm -1 | animation estimate valid 1 desired 0.0 modeled 90.0 | head 1 fatal 1
[15:12:33] DEFENSE PROFILE -> #2 | profile mass 1.00 | historical family 11 arm 3 | animation estimate valid 0 desired 50.0 modeled 0.0 | head 1 fatal 1
[15:12:34] DEFENSE DIAG -> #2 | firing exposure | projected head 0 | authoritative head unavailable
'''
        with tempfile.TemporaryDirectory() as folder:
            p = Path(folder)/'log.txt'; p.write_text(text)
            result = review(p)
        observed = result['defense_profile_observations']
        self.assertEqual(observed['matched_profile_events'], 3)
        self.assertEqual(observed['head_events'], 3)
        self.assertEqual(observed['head_events_with_client_yaw_agreement'], 1)
        self.assertEqual(observed['head_events_with_client_yaw_mismatch'], 1)
        self.assertEqual(observed['head_events_without_animation_estimate'], 1)
        self.assertEqual(result['defense_diagnostic_labels'], {'firing exposure': 1})
