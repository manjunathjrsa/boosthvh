"""Audit incoming contacts per logged session without inferring server poses."""

import argparse
from collections import Counter, defaultdict
import hashlib
import json
import math
from pathlib import Path
import re

if __package__:
    from .opponent_aliases import diagnostic_names
else:
    from opponent_aliases import diagnostic_names

SESSION = re.compile(r'^=+ Session (.*?) =+\s*$')
EVENT = re.compile(r'\b(HURT BY|KILLED BY|SHOT AT ME)\s*-> (.*?) \(#(\d+)\)')


def speed_band(value):
    if not isinstance(value, (int, float)) or not math.isfinite(value) or value < 0:
        return 'unknown'
    if value <= 5:
        return '0-5'
    if value < 305:
        return '5-305'
    return '305-940' if value < 940 else '940+'


def count_events(lines, name):
    counts = Counter()
    cohorts = defaultdict(Counter)
    names = {alias.casefold() for alias in diagnostic_names(name)}
    for line in lines:
        match = EVENT.search(line)
        if not match or match[2].casefold() not in names:
            continue
        kind = match[1]
        if kind == 'SHOT AT ME':
            counts['nearby_shot_bundles'] += 1
            counts['hit_bundles'] += '| hit me |' in line
            continue
        if kind == 'KILLED BY':
            counts['deaths'] += 1
            counts['headshot_deaths'] += '| headshot' in line
            continue
        counts['hurt_events'] += 1
        head = bool(re.search(r'\| head,', line))
        counts['head_hurt_events'] += head
        movement = re.search(r'me: (\w+), speed (\d+)', line)
        speed = re.search(r'speed before the hit (\d+)', line)
        firing = 'firing packet' in line
        cohort = (movement[1] if movement else 'unknown',
                  'firing' if firing else 'firing-unknown',
                  'before-hit-speed' if speed else 'event-speed' if movement else 'speed-unknown',
                  speed_band(int(speed[1]) if speed else int(movement[2]) if movement else None))
        row = cohorts['|'.join(cohort)]
        row['hurt_events'] += 1
        row['head_hurt_events'] += head
    return {'counts': dict(counts), 'hurt_cohorts': dict(cohorts)}


def captured_events(lines, name):
    rows, invalid = [], 0
    names = {alias.casefold() for alias in diagnostic_names(name)}
    for line in lines:
        if 'OPP CAP JSON -> ' not in line:
            continue
        try:
            row = json.loads(line.split('OPP CAP JSON -> ', 1)[1])
            if not isinstance(row, dict):
                raise ValueError('capture must be an object')
            if row['kind'] in ('player_hurt', 'player_death', 'weapon_fire', 'bullet_impact'):
                for field in ('slot', 'local', 'attacker', 'victim', 'generation', 'session', 'seq'):
                    if type(row[field]) is not int:
                        raise ValueError('invalid event identity')
                if not isinstance(row['run'], str):
                    raise ValueError('invalid process identity')
                if not isinstance(row.get('name'), str):
                    raise ValueError('invalid opponent name')
                for field in ('my_speed', 'my_history_age'):
                    value = row.get(field)
                    if value is not None and (not isinstance(value, (int, float)) or not math.isfinite(value)):
                        raise ValueError('invalid historical observation')
                rows.append(row)
        except (ValueError, KeyError, TypeError):
            invalid += 1
    connections = {tuple(row[field] for field in ('run', 'session', 'slot', 'generation'))
                   for row in rows if row['name'].casefold() in names}
    unique, conflicts = {}, set()
    for row in rows:
        try:
            key = tuple(row[field] for field in ('run', 'session', 'slot', 'generation', 'seq'))
            if key[:4] not in connections:
                continue
            if key in unique and unique[key] != row:
                conflicts.add(key)
            unique[key] = row
        except (KeyError, TypeError):
            invalid += 1
    rows = [row for key, row in unique.items() if key not in conflicts]
    incoming = [row for row in rows if row['kind'] == 'player_hurt'
                and row.get('victim') == row.get('local') and row.get('attacker') == row.get('slot')]
    cohorts = defaultdict(Counter)
    fires, paired, ambiguous = {}, set(), set()
    paired_hurts = 0
    for row in rows:
        number = row.get('latest_fire')
        if type(number) is not int or number <= 0:
            continue
        key = tuple(row[field] for field in ('run', 'session', 'slot', 'generation')) + (number,)
        if row['kind'] == 'weapon_fire':
            if key in fires:
                ambiguous.add(key)
            fires[key] = row
        elif row in incoming and key in fires and key not in ambiguous:
            fire_time, hurt_time = fires[key].get('real'), row.get('real')
            if all(isinstance(t, (int, float)) and math.isfinite(t) for t in (fire_time, hurt_time)):
                if 0 <= hurt_time - fire_time <= .5:
                    paired.add(key)
                    paired_hurts += 1
    for row in incoming:
        known = bool(row.get('my_history'))
        fields = ('my_movement', 'my_firing', 'my_configuration', 'weapon')
        # Speed and history age remain observations, never defaulted to zero.
        condition = {field: row.get(field) for field in fields}
        condition['speed_band'] = speed_band(row.get('my_speed'))
        condition['distance'] = None
        condition['latency'] = None
        if not known:
            condition = {'history': 'unknown', 'weapon': row.get('weapon')}
        key = json.dumps(condition, sort_keys=True)
        cohorts[key]['hurt_events'] += 1
        cohorts[key]['head_hurt_events'] += row.get('hitgroup') == 1
    head_events = []
    for row in incoming:
        if row.get('hitgroup') != 1:
            continue
        event = {field: row.get(field) for field in
                 ('run', 'session', 'slot', 'generation', 'seq', 'real', 'name', 'weapon', 'damage')}
        event['history_known'] = bool(row.get('my_history'))
        fields = ('my_input', 'my_configuration', 'my_history_age', 'my_speed', 'my_movement',
                  'my_firing', 'my_pitch', 'my_yaw', 'my_choked')
        event['estimated_context'] = {field: row.get(field) for field in fields} if event['history_known'] else None
        head_events.append(event)
    known_heads = [row for row in incoming if row.get('hitgroup') == 1 and row.get('my_history')]
    return {'event_records': len(rows), 'incoming_hurt_events': len(incoming),
            'connections': len(connections), 'logged_names': sorted({row['name'] for row in rows}),
            'incoming_head_hurt_events': sum(row.get('hitgroup') == 1 for row in incoming),
            'history_unknown_hurt_events': sum(not row.get('my_history') for row in incoming),
            'fire_groups_with_incoming_hurt_hint': len(paired),
            'incoming_hurt_events_with_fire_hint': paired_hurts,
            'incoming_hurt_events_without_fire_hint': len(incoming) - paired_hurts,
            'unmatched_fire_events': sum(row['kind'] == 'weapon_fire' for row in rows) - len(paired),
            'invalid_records': invalid, 'conflicting_event_keys': len(conflicts),
            'head_share_of_hurt_events': len(head_events) / len(incoming) if incoming else None,
            'head_events': head_events,
            'head_context_counts': {
                'known': len(known_heads), 'unknown': len(head_events) - len(known_heads),
                'firing': sum(row.get('my_firing') == 1 for row in known_heads),
                'non_firing': sum(row.get('my_firing') == 0 for row in known_heads),
                'firing_unknown': sum(row.get('my_firing') not in (0, 1) for row in known_heads)},
            'hurt_cohorts': dict(cohorts)}


def report(paths, name):
    sessions, seen = [], {}
    names = diagnostic_names(name)
    for path in paths:
        raw = Path(path).read_bytes()
        text = raw.decode('utf-16' if raw[:2] in (b'\xff\xfe', b'\xfe\xff') else 'utf-8-sig', errors='replace')
        groups = []
        for line in text.splitlines():
            match = SESSION.fullmatch(line)
            if match:
                groups.append((match[1], []))
            elif groups:
                groups[-1][1].append(line)
        for stamp, lines in groups:
            relevant = [line for line in lines if any(alias.casefold() in line.casefold() for alias in names)]
            if not relevant:
                continue
            fingerprint = hashlib.sha256(('\n'.join(lines)).encode()).hexdigest()
            if fingerprint in seen:
                seen[fingerprint]['copied_sources'].append(str(path))
                continue
            build_lines = [line for line in lines if 'COMPITATOR v' in line]
            builds = sorted(set(re.findall(r'COMPITATOR (v[\w.\-]+)', '\n'.join(build_lines))))
            entry = {'source': str(path), 'copied_sources': [], 'session': stamp,
                     'session_sha256': fingerprint, 'builds': builds,
                     **count_events(lines, name), 'capture': captured_events(lines, name)}
            if not entry['counts'] and not entry['capture']['event_records']:
                continue
            seen[fingerprint] = entry
            sessions.append(entry)
    return {'focus': name, 'diagnostic_aliases': names,
            'alias_association': 'user-supplied display names' if len(names) > 1 else 'requested display name',
            'sessions': sessions,
            'limits': ['Nearby-shot bundles are filtered client observations, not all bullets directed at the player.',
                       'Hurt events, death events and bundles have separate denominators and must not be added together.',
                       'Missing history, weapon, distance and latency stay unknown. Event-time state can follow a hit or death.',
                       'Fire/hurt pairs use preceding connection-scoped fire hints within 500 ms. They are estimates, not bullet identities.',
                       'Unmatched weapon-fire events may target other players and are excluded from head-hit denominators.',
                       'Normal matches are observational. These records cannot establish a causal defensive improvement.',
                       'Different session hashes are kept separate, including overlapping or truncated copies.']}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('logs', nargs='+', type=Path)
    parser.add_argument('--name', default='NIGHT1717')
    parser.add_argument('--output', required=True, type=Path)
    args = parser.parse_args()
    result = report(args.logs, args.name)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(result, indent=2, allow_nan=False) + '\n', encoding='utf-8')
    for session in result['sessions']:
        print(session['session'], session['counts'])


if __name__ == '__main__':
    main()
