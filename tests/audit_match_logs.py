"""Audit every session in supplied logs; never pool potentially copied files.

Usage: python tests/audit_match_logs.py LOG [LOG ...] --output REPORT.json
Miss labels and pose/prediction checks are client diagnoses, not server truth.
"""
import argparse
from collections import Counter
import hashlib
import json
from pathlib import Path
import re
from statistics import median


def audit(path):
    raw = path.read_bytes()
    lines = raw.decode('utf-8', errors='replace').splitlines()
    sessions = []
    current = None
    outcomes = Counter()
    ticks = Counter()
    pings = []
    errors = []
    evidence = []
    for number, line in enumerate(lines, 1):
        match = re.search(r'=== Session (.*?) ===', line)
        if match:
            current = {'start': match[1], 'line': number, 'outcomes': Counter()}
            sessions.append(current)
        if 'MY SHOT ' in line:
            parts = [part.strip() for part in line.split('|')]
            outcome = next((p.split(',')[0] for p in parts
                            if re.match(r'^(HIT |MISS(?:\b)|UNKNOWN(?:\b)|UNREGISTERED)', p)), 'unclassified')
            outcomes[outcome] += 1
            if current is not None:
                current['outcomes'][outcome] += 1
            ping = re.search(r'ping (\d+) ms', line)
            if ping:
                pings.append(int(ping[1]))
        tick = re.search(r'\| tickrate (\d+)', line)
        if tick:
            ticks[tick[1]] += 1
        error = re.search(r'PREDICT CHECK.*?his feet were (\d+) units off', line)
        if error:
            errors.append(int(error[1]))
        if any(key in line for key in ('AIR ACCELERATE', 'LAG RECORDS', 'CONNECTION', 'MAP        ')):
            evidence.append({'line': number, 'session': current['start'] if current else None,
                             'text': line})
    return {'path': str(path.resolve()), 'sha256': hashlib.sha256(raw).hexdigest(),
            'lines': len(lines), 'last_line': lines[-1] if lines else '',
            'sessions': sessions, 'shot_outcomes': outcomes,
            'shot_rows': sum(outcomes.values()), 'tickrate_observations': ticks,
            'shot_ping_median_ms': median(pings) if pings else None,
            'prediction_checks': len(errors),
            'estimated_position_error_median_units': median(errors) if errors else None,
            'capability_evidence': evidence,
            'legacy_hits_taken_rows': sum('HIT TAKEN' in l for l in lines),
            'legacy_death_rows': sum('DIED ' in l for l in lines)}


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('logs', nargs='+', type=Path)
    parser.add_argument('--output', required=True, type=Path)
    args = parser.parse_args()
    files = [audit(path) for path in args.logs]
    seen = Counter(s['start'] for f in files for s in f['sessions'])
    result = {
        'limitations': [
            'Files may share copied sessions; per-file totals must not be added together.',
            'Miss labels and reconstructed positions are client estimates.',
            'No complete server plugin list, roll acceptance or authoritative hitboxes are logged.',
            'Missing feature evidence means unknown, not unsupported.',
            'Historical builds and settings differ; pooled outcomes are not a current-build benchmark.'
        ],
        'overlapping_session_timestamps': {s: n for s, n in seen.items() if n > 1},
        'files': files,
    }
    args.output.write_text(json.dumps(result, indent=2, ensure_ascii=True) + '\n', encoding='utf-8')
    for f in files:
        print(Path(f['path']).name, 'sessions=', len(f['sessions']),
              'shots=', f['shot_rows'], 'median_ping=', f['shot_ping_median_ms'],
              'estimated_position_error=', f['estimated_position_error_median_units'])
        print(json.dumps(f['shot_outcomes'], sort_keys=True))
    print('Overlapping session timestamps:', len(result['overlapping_session_timestamps']))
