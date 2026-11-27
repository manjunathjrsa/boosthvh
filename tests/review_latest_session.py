"""Summarize a frozen session without treating client miss labels as server truth."""
import argparse
from collections import Counter
import hashlib
import json
from pathlib import Path
import re


def review(path):
    raw = path.read_bytes()
    text = raw.decode('utf-8', errors='replace')
    headers = list(re.finditer(r'^=+ Session (.*?) =+\s*$', text, re.MULTILINE))
    if not headers:
        raise ValueError('No session header')
    lines = text[headers[-1].end():].splitlines()
    counts, labels, planner = Counter(), Counter(), Counter()
    defense, diagnostics = Counter(), Counter()
    forecast, shift_events, spikes = Counter(), Counter(), Counter()
    bone_failures = deferred = ignored_body = 0
    maintenance_max = 0.0
    shifts = []
    for line in lines:
        if 'MY SHOT ' in line and 'EXTRAPOLATED' in line:
            forecast['extrapolated_shots'] += 1
            forecast['extrapolated_head_hits'] += 'HIT head' in line
            forecast['extrapolated_zero_lead_shots'] += 'EXTRAPOLATED 0 ms' in line
        if 'MY SHOT ' in line:
            result = next((p.strip() for p in line.split('|') if re.match(r'^(HIT |MISS\b|UNKNOWN\b|UNREGISTERED)', p.strip())), '')
            kind = 'head' if result.startswith('HIT head') else 'body' if result.startswith('HIT ') else 'miss' if result.startswith('MISS') else 'unknown'
            counts[kind] += 1
            labels[result.split(',')[0]] += 1
        if 'KILLED BY ' in line:
            counts['deaths'] += 1
            counts['head_deaths' if '| headshot' in line else 'body_deaths'] += 1
        if 'COMBAT PLANNER' in line:
            # v7.6.33 logs drop "cache hits" (the trace cache was removed); older logs keep it.
            match = re.search(r'prepared (\d+) reused (\d+).*?complete (\d+).*?fallback (\d+).*?traces (\d+)(?: cache hits (\d+))?', line)
            if match:
                planner.update(dict(zip(['prepared', 'reused', 'defense_complete', 'defense_fallback', 'world_traces'], map(int, match.groups()[:5]))))
                if match[6] is not None:
                    planner['trace_cache_hits'] += int(match[6])
            # v7.6.32 fields; older logs do not have them.
            match = re.search(r'offered a prepared point (\d+), stale (\d+), failed current check (\d+)', line)
            if match:
                planner.update(dict(zip(['fire_scans_offered_prepared', 'prepared_stale', 'prepared_failed_check'], map(int, match.groups()))))
            match = re.search(r'\(no threat (\d+), budget (\d+), state (\d+)\)', line)
            if match:
                planner.update(dict(zip(['defense_no_threat', 'defense_budget', 'defense_state'], map(int, match.groups()))))
        if 'ANIMATION WORK' in line:
            match = re.search(r'failures (\d+).*?deferred new updates (\d+).*?maintenance avg/max ([\d.]+)/([\d.]+)', line)
            if match:
                bone_failures += int(match[1]); deferred += int(match[2])
                maintenance_max = max(maintenance_max, float(match[4]))
        if 'DEFENSE FEEDBACK' in line:
            match = re.search(r'head (\d+) fatal (\d+) damage (\d+) \| body damage counts (\d+)', line)
            if match and match[1] == '0' and match[2] == '0' and match[4] == '0':
                ignored_body += int(match[3])
        if 'SHIFT ROLLBACK' in line:
            shifts.append(line.strip())
        # v7.6.33: packet-count grading, the learned arrival shift, combat shift ladder and movement strikes
        if 'PREDICT CHECK ->' in line:
            match = re.search(r'predicted (\d+), real (\d+)', line)
            if match:
                predicted, real = int(match[1]), int(match[2])
                forecast['checks'] += 1
                forecast['packet_count_right'] += predicted == real
                forecast['packet_count_under'] += real > predicted
                forecast['packet_count_over'] += real < predicted
            match = re.search(r'arrival shift ([+-]?\d+), next ([+-]?\d+)', line)
            if match:
                forecast[f'checks_with_shift_{int(match[1])}'] += 1
        for event in ('SHIFT COMBAT', 'SHIFT MOVEMENT', 'SHIFT OBSERVED'):
            if event + ' ->' in line:
                shift_events[event.split()[1].lower()] += 1
        if 'SHIFT OBSERVED' in line and 'combat burst' in line:
            shift_events['clean_combat_bursts'] += 1
        if 'SPIKE ' in line and 'frame took' in line:
            spikes['transition' if 'connection or level change' in line else 'gameplay'] += 1
        if 'DEFENSE PROFILE ->' in line:
            match = re.search(r'profile mass ([\d.]+).*?historical family (-?\d+) arm (-?\d+).*?animation estimate valid (\d+) desired (-?[\d.]+) modeled (-?[\d.]+).*?head (\d+)', line)
            if match:
                mass, family, arm, valid, desired, modeled, head = match.groups()
                if family == '11' and 0 <= int(arm) < 4 and float(mass) >= .5:
                    defense['matched_profile_events'] += 1
                    defense[f'profile_{arm}_events'] += 1
                    if head == '1':
                        defense['head_events'] += 1
                        if valid == '1':
                            error = abs((float(modeled)-float(desired)+180.) % 360.-180.)
                            defense['head_events_with_client_yaw_agreement' if error <= 10. else 'head_events_with_client_yaw_mismatch'] += 1
                        else:
                            defense['head_events_without_animation_estimate'] += 1
        if 'DEFENSE DIAG ->' in line:
            match = re.search(r'DEFENSE DIAG -> #\d+ \| ([^|]+)', line)
            if match:
                diagnostics[match[1].strip()] += 1
    return {
        'source': str(path), 'sha256': hashlib.sha256(raw).hexdigest(),
        'session': headers[-1][1], 'last_entry': next((l for l in reversed(lines) if l.strip()), ''),
        'shot_outcomes': {k: counts[k] for k in ['head', 'body', 'miss', 'unknown']},
        'deaths': {k: counts[k] for k in ['deaths', 'head_deaths', 'body_deaths']},
        'client_outcome_labels': dict(labels), 'planner_windows_total': dict(planner),
        'record_bone_failures': bone_failures, 'deferred_updates': deferred,
        'maximum_record_maintenance_ms': maintenance_max,
        'nonfatal_body_health_damage_ignored_by_defense': ignored_body,
        'shift_rollbacks': shifts,
        'forecast': dict(forecast),
        'shift_events': dict(shift_events),
        'frame_spikes': dict(spikes),
        'defense_profile_observations': dict(defense),
        'defense_diagnostic_labels': dict(diagnostics),
        'limitations': ['Counters cover completed log windows; the last partial window is absent.',
                       'Client miss categories are hypotheses; this is not proof of server timing or resolver failure.',
                       'Client modeled yaw agreement does not establish server hitbox agreement or explain the enemy resolver.',
                       'No counterfactual gameplay gain can be computed for the fixes.']
    }


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('snapshot', type=Path)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    result = review(args.snapshot)
    args.output.write_text(json.dumps(result, indent=2, ensure_ascii=True) + '\n', encoding='utf-8')
    print(json.dumps(result, indent=2, ensure_ascii=True))
