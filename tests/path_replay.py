"""Offline replay of extrapolated shots from PATH lines (Path_Log.hpp, v1).

For every PATH SHOT it rebuilds the target's update history before the shot and where the server really had him when
the shot ran: the server keeps a player where his last packet left him, so his true feet are the origin of his last
update with simulation time <= the shot's server time (a later update with an earlier sim time can't exist). A shot is
graded only if an update after the shot's server time arrived too (otherwise his true spot isn't known yet).

Predictors are plain functions predict(history, shot) -> feet[3]. The client's own guess is the baseline ("logged").
Train on older sessions, test once on newer ones:

    python tests/path_replay.py LOG [LOG ...] --split 2026-11-25
"""
import argparse
import math
import re
import statistics
from pathlib import Path

UPDATE = re.compile(r"PATH UPDATE -> #(\d+) \| seq (\d+) \| sim ([\d.-]+) \| real ([\d.-]+) \| ticks (\d+) \| pos ([\d.-]+) ([\d.-]+) ([\d.-]+) \| ground (\d) \| break (\d)")
SHOT = re.compile(r"PATH SHOT   -> #(\d+) \| serial (\d+) \| server ([\d.-]+) \| real ([\d.-]+) \| interval ([\d.]+) \| latency ([\d.]+) \| eye ([\d. -]+) \| dir ([\d. -]+) \| aim ([\d. -]+) \| feet ([\d. -]+) \| lead ([\d.-]+) \| mode (\d) \| chance ([\d.-]+)")
SESSION = re.compile(r"=== Session (\S+ \S+)")
RESET = re.compile(r"PATH RESET -> #(\d+)")


def vec(text):
    return [float(x) for x in text.split()]


def load(paths):
    shots = []
    for path in paths:
        session = None
        updates = {}
        pending = []
        def reset_target(n):
            updates.pop(n, None)
            for shot in pending:
                if shot['target'] == n and shot['truth'] is None:
                    shot['invalidated'] = True
        for line in Path(path).read_text(encoding="utf-8", errors="replace").splitlines():
            match = SESSION.search(line)
            if match:
                shots.extend(s for s in pending if s["truth"] is not None)
                session, updates, pending = match[1], {}, []
                continue
            match = RESET.search(line)
            if match:
                reset_target(int(match[1]))
                continue
            match = UPDATE.search(line)
            if match:
                n = int(match[1])
                update = {"seq": int(match[2]), "sim": float(match[3]), "real": float(match[4]), "ticks": int(match[5]),
                          "pos": [float(match[6]), float(match[7]), float(match[8])], "ground": match[9] == "1", "break": match[10] == "1"}
                history = updates.setdefault(n, {})
                # Older v1 logs have no reset marker. Sequence rewind starts
                # a new life; never retain high sequence numbers from the old one.
                if history and update['seq'] <= max(history):
                    if history.get(update['seq']) == update:
                        continue
                    reset_target(n)
                    history = updates.setdefault(n, {})
                previous = history.get(update['seq'] - 1)
                history[update["seq"]] = update
                # Grade open shots at him once an update past their server time is here
                for shot in pending:
                    if shot['target'] == n and shot['truth'] is None and not shot.get('invalidated'):
                        if shot['last_sim'] < update['sim'] <= shot['server'] + .0005:
                            shot['packet_count'] += 1
                            shot['last_sim'] = update['sim']
                    if shot["target"] == n and shot["truth"] is None and not shot.get('invalidated') and update["sim"] > shot["server"] + .0005:
                        # Missing updates cannot establish a bracketing position.
                        if previous and previous['sim'] <= shot['server'] and previous['sim'] < update['sim']:
                            shot['truth'] = previous['pos']
                            shot['grade_real'] = update['real']
                continue
            match = SHOT.search(line)
            if match and session is not None:
                n = int(match[1])
                history = sorted(updates.get(n, {}).values(), key=lambda u: (u['real'], u['seq']))
                shot = {"session": session, "target": n, "serial": int(match[2]), "server": float(match[3]), "real": float(match[4]),
                        "interval": float(match[5]), "latency": float(match[6]), "eye": vec(match[7]), "dir": vec(match[8]),
                        "aim": vec(match[9]), "feet": vec(match[10]), "lead": float(match[11]), "mode": int(match[12]),
                        "chance": float(match[13]), "history": [u for u in history if u["real"] <= float(match[4]) + 1e-4][-32:], "truth": None}
                shot['packet_count'] = 0
                shot['last_sim'] = shot['history'][-1]['sim'] if shot['history'] else shot['server']
                pending.append(shot)
        shots.extend(s for s in pending if s["truth"] is not None)
    return shots


def error(shot, feet):
    return math.dist(feet, shot["truth"])


def logged(history, shot):
    return shot["feet"]


def no_lead(history, shot):
    return history[-1]["pos"] if history else shot["feet"]


def evaluate(shots, predictor, radius=12.0):
    errors = [error(s, predictor(s["history"], s)) for s in shots]
    if not errors:
        return None
    return {"shots": len(errors), "within": sum(e <= radius for e in errors) / len(errors), "median": statistics.median(errors)}


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("logs", nargs="+")
    parser.add_argument("--split", default=None, help="sessions before this date (YYYY-MM-DD) train, the rest test")
    parser.add_argument("--radius", type=float, default=12.0)
    args = parser.parse_args()
    shots = load(args.logs)
    print('Position reconstruction only; not authoritative server hitboxes, hits or kills.')
    print(f"graded extrapolated shots: {len(shots)} in {len({s['session'] for s in shots})} sessions")
    sets = {"all": shots}
    if args.split:
        sets = {"train": [s for s in shots if s["session"] < args.split], "test": [s for s in shots if s["session"] >= args.split]}
    for name, subset in sets.items():
        for label, predictor in (("logged (client)", logged), ("no lead", no_lead)):
            result = evaluate(subset, predictor, args.radius)
            if result:
                print(f"{name:5} {label:16} shots {result['shots']:5} | within {args.radius:.0f} units {100 * result['within']:5.1f}% | median error {result['median']:6.1f}")


if __name__ == "__main__":
    main()
