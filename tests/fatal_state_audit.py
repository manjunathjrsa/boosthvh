"""Enemy head rate on me by my state, with fatal shots moved off my post-death state.

Before v7.6.11, SHOT AT ME and HURT BY read my speed, ground state and choke when the event arrived. The shot that
kills me arrives with my death, and a dead player has no ground entity and almost no speed, so the fatal shot read
"air, speed 1, in air". Correction: a fatal shot (KILLED BY right after its SHOT AT ME) takes the state of the last
earlier line (an earlier shot, any enemy, within 3 s) before its HURT BY; without one it is "unknown". Misses logged
between KILLED BY and the next spawn are dropped (the server can't hit a dead player). v7.6.11 logs end with
", state of the packet he shot at" and need no correction.

Usage: python tests/fatal_state_audit.py LOG [--version v7.6 ...]
"""
import argparse
import collections
import re
import sys
from pathlib import Path

STATE = re.compile(r"me: (?:me: )?([a-z, ]+?), speed (\d+), (on ground|in air), last packet choked (\d+) and "
                   r"moved (\d+) units \(lagcomp (intact|BROKEN)\)")
SHOT = re.compile(r"SHOT AT ME -> (.*?) \(#(\d+)\) \| (hit me|missed by \d+ units)")


def seconds(line):
    hours, minutes, secs = map(int, line[1:9].split(":"))
    return hours * 3600 + minutes * 60 + secs


def bucket(state):
    if state is None:
        return "unknown (first shot killed me)"
    speed, ground = int(state[1]), state[2]
    if ground == "on ground":
        return "ground standing <5" if speed < 5 else "ground moving 5-250" if speed < 250 else "ground 250+"
    return "air <300" if speed < 300 else "air 300-940" if speed < 940 else "air 940+"


def session_version(lines, index):
    for line in lines[index + 1:index + 4]:
        match = re.search(r"COMPITATOR (v[\d.]+)", line)
        if match:
            return match.group(1)
    return ""


def collect(lines, versions):
    rows = []
    dead = False
    keep = not versions
    for index, line in enumerate(lines):
        if line.startswith("=") and "Session" in line:
            dead = False
            if versions:
                version = session_version(lines, index)
                keep = any(version == v or version.startswith(v + ".") for v in versions)
            continue
        if not keep or len(line) < 10 or line[0] != "[":
            continue
        if "FIRE RESET -> local spawn" in line:
            dead = False
            continue
        if "KILLED BY" in line:
            dead = True
            continue
        shot = SHOT.search(line)
        state = STATE.search(line)
        if not shot or not state:
            continue
        number, result = shot.group(2), shot.group(3)
        tag = "(#%s)" % number
        fatal = any("KILLED BY" in lines[j] and tag in lines[j] for j in range(index + 1, min(len(lines), index + 3)))
        if dead and not fatal:
            continue
        head = False
        hurt = index
        if result == "hit me":
            for j in range(index - 1, max(0, index - 8), -1):
                if "HURT BY" in lines[j] and tag in lines[j]:
                    hurt, head = j, "| head," in lines[j]
                    break
        logged = state.groups()
        corrected = logged
        if "state when logged" in line:
            corrected = None  # v7.6.11+: no packet from when he fired, the live state may be post-death
        elif fatal and "state of the packet he shot at" not in line:
            corrected = None
            for j in range(hurt - 1, max(0, hurt - 300), -1):
                if lines[j].startswith("="):
                    break
                if "PREDICTION ERROR" in lines[j] and ("deadflag" in lines[j] or "m_lifeState" in lines[j]):
                    continue
                earlier = STATE.search(lines[j])
                if earlier:
                    if (seconds(lines[hurt]) - seconds(lines[j])) % 86400 <= 3:
                        corrected = earlier.groups()
                    break
        rows.append((logged, corrected, head, fatal))
    return rows


def table(rows, column, title):
    counts = collections.defaultdict(collections.Counter)
    for row in rows:
        key = bucket(row[column])
        counts[key]["shots"] += 1
        counts[key]["head"] += row[2]
        counts[key]["deaths"] += row[3]
    print(title)
    for key in sorted(counts):
        c = counts[key]
        print(f"  {key:32} enemy shots {c['shots']:5}  my head hit {c['head']:4} "
              f"({100 * c['head'] / c['shots']:5.1f}%)  deaths {c['deaths']:4}")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("log", type=Path)
    parser.add_argument("--version", nargs="*", default=[], help="only sessions of these versions (v7.6 matches v7.6.x)")
    args = parser.parse_args()
    sys.stdout.reconfigure(encoding="utf-8")
    lines = args.log.read_text(encoding="utf-8", errors="replace").splitlines()
    rows = collect(lines, args.version)
    print(f"enemy shots {len(rows)}, head hits {sum(r[2] for r in rows)}, fatal {sum(r[3] for r in rows)}")
    table(rows, 0, "AS LOGGED")
    table(rows, 1, "CORRECTED")


if __name__ == "__main__":
    main()
