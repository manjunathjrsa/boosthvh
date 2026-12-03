"""Read-only log audit. Reports observations, never counterfactual kills."""
import argparse
import collections
import json
import re
from pathlib import Path


SESSION_HEADER = re.compile(r'^=+ Session (\d{4}-\d{2}-\d{2} \d{2}:\d{2}:\d{2}) =+\s*$')


def summarize_shots(counts):
    total = sum(counts.values())
    confirmed = total - counts['unconfirmed'] - counts['unrecognized']
    return {
        'shots': total,
        'confirmed': confirmed,
        'outcomes': dict(counts),
        'head_contact_rate_confirmed': counts['head_contact'] / confirmed if confirmed else None,
    }


def read_sessions(path):
    lines = path.read_text(encoding="utf-8", errors="replace").splitlines()
    headers = [(match[1], index) for index, line in enumerate(lines)
               if (match := SESSION_HEADER.fullmatch(line))]
    ends = [index for _, index in headers[1:]] + [len(lines)]
    sessions = [(session, start, end) for (session, start), end in zip(headers, ends)]
    return lines, sessions


def audit(path, session=None):
    lines, sessions = read_sessions(path)
    matches = [(start, end) for stamp, start, end in sessions if session is None or stamp == session]
    if not matches:
        raise ValueError(f'Session not found: {session}' if session else 'No session headers found')
    return audit_range(path, lines, *matches[-1])


def audit_range(path, lines, start, end):
    opponents = collections.defaultdict(collections.Counter)
    resolver = collections.defaultdict(collections.Counter)
    angles = collections.defaultdict(collections.Counter)
    records = collections.defaultdict(collections.Counter)
    waits = 0
    for line in lines[start:end]:
        waits += "AIM WAIT ->" in line
        match = re.search(r"(MY SHOT|KILLED BY)\s*-> (.*?) \(#", line)
        if not match:
            continue
        event, opponent = match.groups()
        counts = opponents[opponent]
        if event == "KILLED BY":
            counts["deaths_to_opponent"] += 1
            continue
        counts["recorded_shot_outcomes"] += 1
        fields = line.split(' | ')[1:]
        result = next((field for field in fields if field.startswith(('HIT ', 'MISS (', 'UNKNOWN', 'UNREGISTERED'))), '')
        if re.match(r'^HIT head\b', result):
            counts["head_contacts"] += 1
            outcome = 'head_contact'
        elif result.startswith('HIT '):
            counts["body_contacts"] += 1
            outcome = 'body_contact'
        elif result.startswith(('UNREGISTERED', 'UNKNOWN')):
            counts["unconfirmed_feedback"] += 1
            outcome = 'unconfirmed'
        elif result.startswith('MISS ('):
            counts["logged_misses"] += 1
            outcome = result
        else:
            counts['unrecognized_outcomes'] += 1
            outcome = 'unrecognized'

        if any(field.startswith('aim head') for field in fields):
            angle = next((re.match(r'^resolver angle (-?\d+(?:\.\d+)?)(?:\s|$)', field) for field in fields
                          if field.startswith('resolver angle ')), None)
            cohort = 'angle_logged' if angle else 'no_angle_logged'
            resolver[cohort][outcome] += 1
            if angle:
                angles[(opponent, angle[1])][outcome] += 1
                age = next((match[1] for field in fields if (match := re.match(r'^lag record (\d+) back\b', field))), 'not_logged')
                records[age][outcome] += 1
    return {
        "log": str(path.resolve()),
        "session": lines[start].strip("= "),
        "last_entry": next((line[:10] for line in reversed(lines[start:end]) if line.startswith("[")), None),
        "sampled_wait_messages": waits,
        "opponents": dict(sorted(opponents.items(), key=lambda entry: entry[1]["deaths_to_opponent"], reverse=True)),
        'head_aim_by_resolver_angle_availability': {key: summarize_shots(counts) for key, counts in resolver.items()},
        'head_aim_by_opponent_and_angle': [
            {'opponent': opponent, 'angle_degrees': float(angle), **summarize_shots(counts)}
            for (opponent, angle), counts in sorted(angles.items())
        ],
        'head_aim_with_angle_by_logged_record_age': {key: summarize_shots(counts) for key, counts in records.items()},
        "paired_gameplay_improvement_percent": None,
        "twenty_percent_target_verified": False,
        "limitation": "Miss reasons are client estimates. Outcomes are observational and server yaw is unavailable in these logs.",
    }


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("log", type=Path)
    parser.add_argument('--session', help='Session timestamp in YYYY-MM-DD HH:MM:SS format. Defaults to latest.')
    args = parser.parse_args()
    try:
        print(json.dumps(audit(args.log, args.session), indent=2))
    except ValueError as error:
        parser.error(str(error))
