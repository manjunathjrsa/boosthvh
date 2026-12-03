"""Evaluate offline angle choices using only sessions preceding the evaluation session."""
import argparse
from collections import Counter, defaultdict
import json
from pathlib import Path

from recent_combat_baseline import audit, audit_range, read_sessions


def threshold_status(required, observed, missing):
    if observed >= required:
        return 'threshold_met_on_recorded_shots'
    if observed + missing < required:
        return 'threshold_out_of_reach_on_recorded_shots'
    return 'unverified_missing_outcomes'


def train(path, holdout):
    lines, sessions = read_sessions(path)
    holdout_indices = [index for index, (session, _, _) in enumerate(sessions) if session == holdout]
    if len(holdout_indices) != 1:
        raise ValueError('Expected one matching evaluation session')
    global_counts = defaultdict(Counter)
    opponents = defaultdict(lambda: defaultdict(Counter))
    recent = defaultdict(lambda: defaultdict(Counter))
    for session, start, end in sessions[:holdout_indices[0]]:
        if session >= holdout:
            continue
        training_rows = audit_range(path, lines, start, end)['head_aim_by_opponent_and_angle']
        # One session of half-life per opponent. Unrelated sessions do not age their history.
        for opponent in {row['opponent'] for row in training_rows if row['confirmed']}:
            for counts in recent[opponent].values():
                counts['shots'] *= 0.5
                counts['hits'] *= 0.5
        for row in training_rows:
            if row['confirmed']:
                angle = row['angle_degrees']
                for counts in (global_counts[angle], opponents[row['opponent']][angle], recent[row['opponent']][angle]):
                    counts['shots'] += row['confirmed']
                    counts['hits'] += row['outcomes'].get('head_contact', 0)
    if not global_counts:
        raise ValueError('No earlier confirmed shots with logged angles')
    return global_counts, opponents, recent


def export_header(path, holdout, output):
    global_counts, opponents, recent = train(path, holdout)

    def rows(history):
        return ',\n'.join('    {' + ', '.join((name, f'{angle:.9g}f' if angle % 1 else f'{angle:.1f}f',
                         f'{counts["shots"]:.9e}f', f'{counts["hits"]:.9e}f')) + '}'
                         for name, angles in history for angle, counts in sorted(angles.items()))

    def name_literal(name):
        # Octal escapes encode UTF-8 bytes without depending on compiler source encoding.
        return '"' + ''.join(f'\\{byte:03o}' for byte in name.encode('utf-8')[:31]) + '"'

    pooled = rows([('""', global_counts)])
    personal = rows((name_literal(name), angles) for name, angles in sorted(opponents.items()))
    recent_rows = rows((name_literal(name), angles) for name, angles in sorted(recent.items()))
    output.write_text(f'''// Generated using sessions before {holdout}.
#pragma once
struct Offline_Resolver_Row {{ const char* Name; float Angle; float Shots; float Hits; }};
inline constexpr Offline_Resolver_Row Offline_Resolver_Pooled[] = {{
{pooled}
}};
inline constexpr Offline_Resolver_Row Offline_Resolver_Personal[] = {{
{personal}
}};
inline constexpr Offline_Resolver_Row Offline_Resolver_Recent[] = {{
{recent_rows}
}};
''', encoding='utf-8')


def evaluate(path, holdout):
    global_counts, opponents, recent = train(path, holdout)

    def pooled_rate(angle):
        counts = global_counts[angle]
        return (counts['hits'] + 1) / (counts['shots'] + 2)

    def personal_rate(opponent, angle, history=opponents):
        counts = history[opponent][angle]
        return (counts['hits'] + 4 * pooled_rate(angle)) / (counts['shots'] + 4)

    rows = audit(path, holdout)['head_aim_by_opponent_and_angle']
    total = sum(row['confirmed'] for row in rows)
    baseline = sum(row['outcomes'].get('head_contact', 0) for row in rows)
    target = 2 * baseline if baseline else None
    required_heads = (20 * total + 22) // 23 if total else None
    report = {'session': holdout, 'confirmed_shots': total, 'baseline_heads': baseline,
              'required_heads_for_100_percent_lift': target,
              'required_heads_for_20_in_23': required_heads,
              'required_heads_for_50_percent_lift': (3 * baseline + 1) // 2 if baseline else None}
    for name, scorer in [('pooled', lambda opponent, angle: pooled_rate(angle)),
                         ('per_opponent', personal_rate),
                         ('recent_per_opponent', lambda opponent, angle: personal_rate(opponent, angle, recent))]:
        matched = heads = 0
        for row in rows:
            choice = max(sorted(global_counts), key=lambda angle: scorer(row['opponent'], angle))
            if choice == row['angle_degrees']:
                matched += row['confirmed']
                heads += row['outcomes'].get('head_contact', 0)
        missing = total - matched
        if target is None:
            status = 'undefined_zero_baseline'
        else:
            status = threshold_status(target, heads, missing)
        report[name] = {'matching_shots': matched, 'observed_heads_on_matches': heads,
                        'observed_non_head_outcomes': matched - heads,
                        'perfect_rate_status': threshold_status(total, heads, missing) if total else 'no_confirmed_shots',
                        'maximum_possible_heads': heads + missing,
                        'target_20_in_23_status': threshold_status(required_heads, heads, missing)
                        if required_heads is not None else 'no_confirmed_shots',
                        'unobserved_alternative_outcomes': missing, 'double_rate_status': status}
    return report


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('log', type=Path)
    parser.add_argument('session')
    parser.add_argument('--export-header', type=Path)
    args = parser.parse_args()
    if args.export_header:
        export_header(args.log, args.session, args.export_header)
    print(json.dumps(evaluate(args.log, args.session), indent=2))
