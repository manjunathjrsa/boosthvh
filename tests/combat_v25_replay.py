"""Deduplicated historical audit and chronological holdout evaluation.

No fabricated counterfactual shots: old logs lack candidate bones and world traces.
Run: python tests/combat_v25_replay.py --output logs/build/V7_6_25_REPLAY.json
"""
import argparse
from collections import Counter, defaultdict
import hashlib
import json
from pathlib import Path
import re
import tempfile
from recent_combat_baseline import audit
from resolver_offline_replay import evaluate

HEADER = re.compile(r'^=+ Session ([\d-]+ [\d:]+) =+\s*$')

def canonical_sessions(paths):
    sessions, copies = {}, Counter()
    sources = []
    for path in paths:
        raw = path.read_bytes()
        sources.append({'path': str(path), 'sha256': hashlib.sha256(raw).hexdigest()})
        lines = raw.decode('utf-8', errors='replace').splitlines()
        starts = [(i, m[1]) for i, line in enumerate(lines) if (m := HEADER.match(line))]
        for j, (start, key) in enumerate(starts):
            end = starts[j+1][0] if j+1 < len(starts) else len(lines)
            block = lines[start:end]
            copies[key] += 1
            if key not in sessions or len(block) > len(sessions[key]): sessions[key] = block
    return dict(sorted(sessions.items())), copies, sources

def report(paths):
    sessions, copies, sources = canonical_sessions(paths)
    opponents = defaultdict(Counter)
    corpus = '\n'.join(line for block in sessions.values() for line in block) + '\n'
    for block in sessions.values():
        for line in block:
            match = re.search(r'(MY SHOT|KILLED BY)\s*-> (.*?) \(#', line)
            if not match: continue
            event, name = match.groups()
            counts = opponents[name]
            if event == 'KILLED BY':
                counts['deaths'] += 1
                counts['deaths_head' if '| headshot' in line else 'deaths_body'] += 1
                continue
            counts['shots'] += 1
            fields = [p.strip() for p in line.split('|')]
            result = next((p for p in fields if re.match(r'^(HIT |MISS\b|UNKNOWN\b|UNREGISTERED)', p)), '')
            kind = 'head' if result.startswith('HIT head') else 'body' if result.startswith('HIT ') else 'miss' if result.startswith('MISS') else 'unknown'
            counts[kind] += 1
    strongest = sorted(opponents, key=lambda n: opponents[n]['deaths'], reverse=True)[:10]
    with tempfile.TemporaryDirectory() as tmp:
        path = Path(tmp) / 'canonical.txt'; path.write_text(corpus, encoding='utf-8')
        latest = audit(path)
        holdouts = []
        # Each holdout trains only on strictly earlier sessions, never later ones.
        for key in list(sessions)[-3:]:
            try: holdouts.append(evaluate(path, key))
            except ValueError as error: holdouts.append({'session': key, 'not_evaluable': str(error)})
    latest.pop('log')
    return {
        'version_under_test': '7.6.25',
        'unique_sessions': len(sessions),
        'session_copies_omitted': sum(copies.values()) - len(sessions),
        'deduplication': 'Same session timestamp: retain longest available copy, then sort chronologically. Player aliases are not merged.',
        'sources': sources,
        'historical_opponents_by_deaths': {name: opponents[name] for name in strongest},
        'latest_played_session': latest,
        'historical_angle_policy_holdouts': holdouts,
        'v25_counterfactual_gameplay_gain': None,
        'limits': [
            'Holdouts evaluate existing historical angle policies on matching logged actions only; they are not a replay of missing v25 geometry.',
            'Candidate matrices, complete wall traces, local model centers and alternative shot outcomes are absent. V25 geometry/defense correctness is tested in the C++ fixtures.',
            'Different versions, weapons, maps, exposure and opponents make pooled rates noncausal.',
            'Native cooldowns and validated server command caps are unchanged.',
            'Three instead of eight default candidate rebuilds is a scheduling reduction, not a measured FPS gain.',
        ]
    }

if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    paths = sorted(Path('logs/runtime').glob('*.txt')) + [Path('Release/Compitator_Ware_Log.txt')]
    result = report(paths)
    args.output.write_text(json.dumps(result, indent=2, ensure_ascii=True) + '\n', encoding='utf-8')
    print(f"Audited {result['unique_sessions']} unique sessions; omitted {result['session_copies_omitted']} copied sessions.")
    print('Chronological holdouts:', ', '.join(row['session'] for row in result['historical_angle_policy_holdouts']))
    print('V25 counterfactual gameplay gain: unmeasurable from these logs.')
