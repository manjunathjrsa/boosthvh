"""Audit an exact opponent alias in one complete session; no invented gains.

Historical filename retained. The former simulation dropped delayed feedback
and mixed slow airborne encounters into its claimed fast-air improvement.
Anonymous diagnostics require an unambiguous slot in the selected session.
"""
import argparse
from collections import Counter, defaultdict
import hashlib
import json
import math
from pathlib import Path
import re
import statistics

SESSION = re.compile(r'^=+ Session (.*?) =+[ \t]*$', re.MULTILINE)
EVENT = re.compile(r'^\[([^]]+)\] (MY SHOT|SHOT AT ME|HURT BY|KILLED BY)\s+-> (.*?) \(#(\d+)\) \| (.*)$')
CHECK = re.compile(r'PREDICT CHECK -> #(\d+).*?predicted (\d+), real (\d+).*?feet were (\d+) units off '
                   r'\(along his motion ([+-]?\d+), sideways ([+-]?\d+), up ([+-]?\d+)\).*?'
                   r'bullet passed (\d+) units from his real spot, ([+-]?\d+) above his feet \(aimed at (\d+)\)')
OUTCOMES = ('head', 'body', 'miss', 'unknown')


def distribution(values):
    if not values:
        return {'count': 0, 'median': None, 'mean': None, 'p95_nearest_rank': None}
    return {'count': len(values), 'median': statistics.median(values), 'mean': statistics.mean(values),
            'p95_nearest_rank': sorted(values)[math.ceil(.95 * len(values)) - 1]}


def hit_rate(counts):
    hits, misses = counts['hit'], counts['miss']
    total = hits + misses
    p = hits / total
    z = 1.96
    denominator = 1 + z * z / total
    center = (p + z * z / (2 * total)) / denominator
    radius = z * math.sqrt(p * (1 - p) / total + z * z / (4 * total * total)) / denominator
    return {'hit': hits, 'miss': misses, 'total': total, 'rate': p, 'wilson_95': [center - radius, center + radius]}


def prediction_summary(rows):
    return {
        'checks': len(rows),
        'packet_count_correct': sum(r['predicted_packets'] == r['observed_packets'] for r in rows),
        'packet_count_under': sum(r['predicted_packets'] < r['observed_packets'] for r in rows),
        'packet_count_over': sum(r['predicted_packets'] > r['observed_packets'] for r in rows),
        'feet_error_units': distribution([r['feet_error'] for r in rows]),
        'absolute_side_error_units': distribution([abs(r['side']) for r in rows]),
        'bullet_distance_from_feet_axis_units': distribution([r['bullet_distance'] for r in rows]),
        'feet_within_12_units': sum(r['feet_error'] <= 12 for r in rows),
    }


def review(path, opponent='Kaise', session=None):
    raw = Path(path).read_bytes()
    # Normalize CRLF for the header regex while preserving physical line numbers.
    text = raw.decode('utf-8', errors='replace').replace('\r\n', '\n')
    headers = list(SESSION.finditer(text))
    candidates = []
    for index, header in enumerate(headers):
        end = headers[index + 1].start() if index + 1 < len(headers) else len(text)
        lines = text[header.end():end].splitlines()
        if session is not None and header[1] != session:
            continue
        if any((m := EVENT.match(line)) and m[3] == opponent for line in lines):
            candidates.append((header[1], lines, text.count('\n', 0, header.end()) + 1))
    if len(candidates) != 1:
        raise ValueError(f'Expected one session for exact alias {opponent!r}; found {len(candidates)}. Use --session.')
    selected, lines, offset = candidates[0]
    identities = defaultdict(set)
    events = []
    for index, line in enumerate(lines):
        match = EVENT.match(line)
        if match:
            when, kind, name, slot, details = match.groups()
            identities[int(slot)].add(name)
            if name == opponent:
                events.append((offset + index, when, kind, int(slot), details))
    slots = {event[3] for event in events}
    clean_slots = {slot for slot in slots if identities[slot] == {opponent}}
    outcomes, groups, deaths, pitch, hurts = (Counter() for _ in range(5))
    by_path, incoming = defaultdict(Counter), defaultdict(Counter)
    damage = kills = backtracks = 0
    evidence = []
    for number, when, kind, slot, details in events:
        evidence.append({'line': number, 'time': when, 'event': kind, 'details': details})
        if kind == 'MY SHOT':
            result = next((p.strip() for p in details.split('|') if re.match(r'^(HIT |MISS\b|UNKNOWN\b|UNREGISTERED\b)', p.strip())), '')
            outcome = ('head' if result.startswith('HIT head') else 'body' if result.startswith('HIT ')
                       else 'miss' if result.startswith('MISS') else 'unknown')
            outcomes[outcome] += 1
            kind = ('forecast' if 'EXTRAPOLATED' in details else 'record'
                    if re.search(r'(?:fresh|stale|lag) record', details) else 'unspecified')
            by_path[kind][outcome] += 1
            back = re.search(r'lag record (\d+) back', details)
            backtracks += bool(back and int(back[1]) > 0)
            contact = re.search(r'^HIT ([^,]+), (\d+) dmg', result)
            if contact:
                groups[contact[1]] += 1
                damage += int(contact[2])
            kills += bool(re.search(r', KILL\b', result))
            arm = re.search(r'pitch arm: aimed as ([+-]?[\d.]+)', details)
            pitch[arm[1] if arm else 'no_explicit_alternative'] += 1
        elif kind == 'SHOT AT ME':
            result = 'hit' if details.startswith('hit me |') else 'miss' if details.startswith('missed by ') else None
            if result is None:
                continue
            incoming['all'][result] += 1
            state = re.search(r'me: (.*?), speed (\d+), (.*?), last packet choked (\d+)', details)
            lag = 'broken' if 'lagcomp BROKEN' in details else 'intact' if 'lagcomp intact' in details else 'unknown'
            if state:
                incoming[f'{state[1]}_{lag}'][result] += 1
                if int(state[2]) >= 940:
                    incoming[f'speed_940_plus_{lag}'][result] += 1
            angle = re.search(r'when he fired ([+-]?[\d.]+)', details)
            if angle:
                incoming[f'yaw_{angle[1]}'][result] += 1
        elif kind == 'HURT BY':
            contact = re.search(r'\| ([^|]+), (\d+) dmg', details)
            if contact:
                hurts[contact[1]] += 1
        elif kind == 'KILLED BY':
            deaths['head' if details.endswith('| headshot') else 'body'] += 1

    checks, pitch_events = [], []
    skipped = 0
    for index, line in enumerate(lines):
        match = CHECK.search(line)
        if match:
            slot, predicted, observed, size, along, side, up, bullet, height, aimed = map(int, match.groups())
            if slot in slots and slot not in clean_slots:
                skipped += 1
            if slot in clean_slots:
                checks.append(dict(line=offset + index, predicted_packets=predicted, observed_packets=observed,
                                   feet_error=size, along=along, side=side, up=up,
                                   bullet_distance=bullet, bullet_height=height, aimed_height=aimed))
        match = re.search(r'PITCH ARM(?: REVERT)? -> #(\d+)', line)
        if match and int(match[1]) in clean_slots:
            pitch_events.append({'line': offset + index, 'text': line})

    return {
        'source': str(path), 'sha256': hashlib.sha256(raw).hexdigest(), 'opponent_exact_alias': opponent,
        'session': selected, 'build_header': next((l for l in lines if re.search(r'\b(?:DEFENSE|COMPITATOR) v', l)), None),
        'slots': sorted(slots), 'ambiguous_slots': sorted(slots - clean_slots),
        'outcomes': {key: outcomes[key] for key in OUTCOMES}, 'recorded_kills': kills,
        'deaths': {'total': sum(deaths.values()), 'head': deaths['head'], 'body': deaths['body']},
        'by_path': {key: {kind: counts[kind] for kind in OUTCOMES} for key, counts in by_path.items()},
        'explicit_older_record_shots': backtracks,
        'outgoing_hitgroups': dict(groups), 'logged_damage_sum_not_net_health_loss': damage,
        'explicit_pitch_alternatives': dict(pitch), 'pitch_events': pitch_events,
        'incoming_observed_shots': {key: hit_rate(counts) for key, counts in incoming.items()},
        'hurt_events_separate_from_shot_matching': dict(hurts),
        'prediction': prediction_summary(checks),
        'prediction_with_correct_packet_count': prediction_summary([r for r in checks if r['predicted_packets'] == r['observed_packets']]),
        'skipped_ambiguous_prediction_checks': skipped, 'prediction_rows': checks, 'event_evidence': evidence,
        'limitations': [
            'Exact alias matching is not verified account identity. Anonymous diagnostics use slots with only this named alias in this session.',
            'Prediction checks are client reconstructions, not authoritative server hitboxes. Feet-axis distance is not head-hitbox distance.',
            'Legacy checks lack shot serials and cannot reliably be paired with individual hits or misses.',
            'Unknown outcomes remain unknown. Hurt-event and shot-match totals can differ; they are reported separately.',
            'Logged damage is not net health loss or evidence that accumulated body hits must kill on this modified server.',
            'AA cohorts are observational, small and not randomized; no cap or angle has a proven causal advantage here.',
            'No simulated improvement percentage, alternative head hits or kills are inferred from this audit.',
        ],
    }


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('log', type=Path)
    parser.add_argument('--opponent', default='Kaise')
    parser.add_argument('--session')
    parser.add_argument('--output', type=Path)
    args = parser.parse_args()
    result = review(args.log, args.opponent, args.session)
    if args.output:
        args.output.write_text(json.dumps(result, indent=2) + '\n', encoding='utf-8')
    print(json.dumps({key: value for key, value in result.items()
                      if key not in ('prediction_rows', 'event_evidence')}, indent=2))
