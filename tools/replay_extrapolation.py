"""Corrected extrapolation replay (r12.9.19).

Scores extrapolated shots by how often the forecast lands within 8 / 16 units of the packet the server really had
when the shot ran, not by median error and not through the forecast selector.

  python tools/replay_extrapolation.py [log files...]      (default: Release/Compitator_Ware_Log*.txt)

For each PATH SHOT:
  history: the PATH UPDATEs received (real <= shot real) before the shot
  truth:   his last PATH UPDATE with sim <= the shot's server time
  live:    the logged PATH SHOT feet
Filters: at least 6 known packets, the last one at most 0.3 s old, the last three within 0.5 s, truth within
0.3 s of the shot and followed by another packet within 0.3 s, live error <= 500, his speed >= 300 u/s.

Models (horizontal):
  arc@live:     constant turn from the last three packets' headings, at the logged lead
  rhythm+arc:   the same arc at the rhythm lead: floor(gap / median of his last 5 packet gaps) groups
                (Boost_Combat_Policy::Rhythm_Lead_Ticks)
  arc@true:     the arc at the true packet time (the ceiling no lead can beat)

Gate for a forecast change: beats live within 16 and within 8 units in both odd and even file halves, and in most
files with 15 or more shots.

From r12.9.19 logs on, PATH SHOT carries "rhythm K / group G"; shots aimed by the rhythm lead are then reported
separately (their logged feet already are the rhythm forecast).
"""
import collections
import glob
import math
import re
import statistics
import sys

UPDATE = re.compile(r'#(\d+) \| seq \d+ \| sim ([\d.]+) \| real ([\d.]+) \| ticks (\d+) \| pos (\S+) (\S+) (\S+)')
SHOT = re.compile(r'#(\d+) \| serial \d+ \| server ([\d.]+) \| real ([\d.]+) \|.*?feet (\S+) (\S+) (\S+) \| lead ([\d.]+)'
                  r'(?:.*?\| rhythm (-?\d+) / group (\d+))?')


def wrap(angle):
    return (angle + math.pi) % (2 * math.pi) - math.pi


def arc(last, speed, heading, turn, time):
    if abs(turn) < 1e-3:
        return last[2] + speed * math.cos(heading) * time, last[3] + speed * math.sin(heading) * time
    return (last[2] + speed / turn * (math.sin(heading + turn * time) - math.sin(heading)),
            last[3] - speed / turn * (math.cos(heading + turn * time) - math.cos(heading)))


def load(files):
    cases = []
    for index, name in enumerate(files):
        updates = collections.defaultdict(list)
        shots = []
        for line in open(name, encoding='utf-8', errors='replace'):
            if 'PATH UPDATE ->' in line:
                m = UPDATE.search(line)
                if m:
                    updates[m.group(1)].append((float(m.group(2)), float(m.group(3)), float(m.group(5)), float(m.group(6))))
            elif 'PATH SHOT   ->' in line:
                m = SHOT.search(line)
                if m:
                    shots.append((m.group(1), float(m.group(2)), float(m.group(3)), float(m.group(4)), float(m.group(5)),
                                  float(m.group(7)), int(m.group(8)) if m.group(8) is not None else None))
        for target, server, real, fx, fy, lead, rhythm in shots:
            history = updates[target]
            known = [u for u in history if u[1] <= real + 1e-4]
            if len(known) < 6:
                continue
            a, b, c = known[-3:]
            if not (a[0] < b[0] < c[0]) or real - c[1] > 0.3 or c[0] - a[0] > 0.5:
                continue
            upto = [u for u in history if u[0] <= server + 1e-4]
            after = [u for u in history if u[0] > server + 1e-4]
            if not upto or not after:
                continue
            truth = upto[-1]
            true_time = truth[0] - c[0]
            if true_time < 0 or server - truth[0] > 0.3 or after[0][0] - truth[0] > 0.3:
                continue
            live = math.hypot(fx - truth[2], fy - truth[3])
            if live > 500:
                continue
            speed = math.hypot(c[2] - b[2], c[3] - b[3]) / (c[0] - b[0])
            if speed < 300:
                continue
            h1 = math.atan2(b[3] - a[3], b[2] - a[2])
            h2 = math.atan2(c[3] - b[3], c[2] - b[2])
            turn = wrap(h2 - h1) / ((c[0] - a[0]) / 2)
            gaps = [known[i + 1][0] - known[i][0] for i in range(len(known) - 6, len(known) - 1)]
            group = statistics.median(gaps)
            rhythm_lead = math.floor((server - c[0]) / group + 1e-3) * group if group > 0 else lead

            def error(time, c=c, speed=speed, heading=h2 + turn * (c[0] - b[0]) / 2, turn=turn, truth=truth):
                p = arc(c, speed, heading, turn, time)
                return math.hypot(p[0] - truth[2], p[1] - truth[3])

            cases.append(dict(file=index, live=live, arc_live=error(lead), rhythm=error(rhythm_lead),
                              true=error(true_time), logged_rhythm=rhythm is not None and rhythm >= 0))
    return cases


def share(cases, key, limit):
    return 100.0 * sum(c[key] <= limit for c in cases) / len(cases) if cases else 0.0


def report(cases):
    print(f'{len(cases)} shots')
    keys = (('live', 'live'), ('arc_live', 'arc@live'), ('rhythm', 'rhythm+arc'), ('true', 'arc@true'))
    for limit in (16, 8):
        print(f'  within {limit:2}: ' + '  '.join(f'{name} {share(cases, key, limit):5.1f}%' for key, name in keys))
    gate = True
    for half, parity in (('odd', 1), ('even', 0)):
        part = [c for c in cases if c['file'] % 2 == parity]
        if not part:
            continue
        row = []
        for limit in (16, 8):
            a, b = share(part, 'live', limit), share(part, 'rhythm', limit)
            gate &= b > a
            row.append(f'within {limit}: live {a:.1f} rhythm+arc {b:.1f}')
        print(f'  {half} files ({len(part)}): ' + ', '.join(row))
    wins = total = 0
    for index in sorted({c['file'] for c in cases}):
        part = [c for c in cases if c['file'] == index]
        if len(part) < 15:
            continue
        total += 1
        wins += share(part, 'rhythm', 16) > share(part, 'live', 16)
    print(f'  rhythm+arc better within 16 in {wins} of {total} files')
    return gate and total > 0 and wins * 2 > total


def main():
    files = sys.argv[1:] or sorted(glob.glob('Release/Compitator_Ware_Log*.txt'))
    cases = load(files)
    if not cases:
        print('no replayable shots')
        return 1
    before = [c for c in cases if not c['logged_rhythm']]
    after = [c for c in cases if c['logged_rhythm']]
    print('Shots aimed by the distribution (pre r12.9.19 forecast):')
    passed = report(before) if before else False
    print('GATE ' + ('PASS' if passed else 'FAIL'))
    if after:
        print('Shots aimed by the rhythm lead (r12.9.19+, live = rhythm forecast):')
        report(after)
    return 0


if __name__ == '__main__':
    sys.exit(main())
