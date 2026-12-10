"""Replay horizontal curve corrections through the shipped C++ predictor.

Keeps each logged shot's lead and selected feet point, then applies the change
between its old and candidate horizontal motion projections. This is a path
counterfactual, not a new shot/ray simulation or a predicted kill percentage.
"""
import argparse
import collections
import json
import math
from pathlib import Path
import re
import statistics
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tests"))
from path_replay import load, SESSION, SHOT

NUMBER = r"([-+\d.]+)"
NAMED = re.compile(r"(?:MY SHOT|SHOT AT ME|HURT BY|KILLED BY)\s*-> (.*?) \(#(\d+)\)")


def metadata(text):
    records, latest, names, pending = {}, {}, {}, collections.defaultdict(list)
    session = None
    for line in text.splitlines():
        match = SESSION.search(line)
        if match:
            session = match[1]
            latest, names, pending = {}, {}, collections.defaultdict(list)
        match = SHOT.search(line)
        if match and session:
            target = int(match[1])
            key = (session, target, int(match[2]), round(float(match[4]), 4))
            records[key] = {"name_before": names.get(target), "name": None}
            latest[target] = key
            pending[target].append(key)
        match = NAMED.search(line)
        if match:
            name, target = match[1], int(match[2])
            for key in pending.pop(target, []):
                if records[key]["name_before"] == name:
                    records[key]["name"] = name
            names[target] = name
        match = re.search(r"PREDICT MOTION -> #(\d+) \| path (.*?) \| raw speed " + NUMBER
                          + r", start speed " + NUMBER + r" \| turn " + NUMBER + r" deg/s.*?fit window (\d+)", line)
        if match and int(match[1]) in latest:
            row = records[latest[int(match[1])]]
            row.update(speed=float(match[4]), turn=math.radians(float(match[5])),
                       fit=int(match[6]) if match[2] == "recent arc" else 0, detailed=True)
            xy = re.search(r"start xy " + NUMBER + " " + NUMBER, line)
            if xy:
                row["velocity"] = [float(xy[1]), float(xy[2])]
        match = re.search(r"PREDICT\s+-> #(\d+).*?speed " + NUMBER + r", turn " + NUMBER + r" deg/s", line)
        if match and int(match[1]) in latest:
            row = records[latest[int(match[1])]]
            if not row.get("detailed"):
                row.update(speed=float(match[2]), turn=math.radians(float(match[3])), fit=0)
    return records


def summarize(rows):
    if not rows:
        return {"cases": 0}
    before, after = [r["before"] for r in rows], [r["after"] for r in rows]
    return {"cases": len(rows), "changed": sum(r["applied"] for r in rows),
            "mean_xy_before": statistics.mean(before), "mean_xy_after": statistics.mean(after),
            "median_xy_before": statistics.median(before), "median_xy_after": statistics.median(after),
            "within_4_5_xy_before": sum(x <= 4.5 for x in before), "within_4_5_xy_after": sum(x <= 4.5 for x in after),
            "within_12_xy_before": sum(x <= 12 for x in before), "within_12_xy_after": sum(x <= 12 for x in after),
            "p90_xy_before": sorted(before)[int((len(before) - 1) * .9)],
            "p90_xy_after": sorted(after)[int((len(after) - 1) * .9)]}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("logs", nargs="+", type=Path)
    parser.add_argument("--runner", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    cases = []
    for source_index, path in enumerate(args.logs):
        data = path.read_bytes()
        text = data.decode("utf-16" if data[:2] in (b"\xff\xfe", b"\xfe\xff") else "utf-8-sig", errors="replace")
        normalized = args.output / f"source-{source_index}.log"
        normalized.write_text(text, encoding="utf-8")
        meta = metadata(text)
        for shot in load([normalized]):
            key = (shot["session"], shot["target"], shot["serial"], round(shot["real"], 4))
            info = meta.get(key, {})
            history = shot["history"]
            vx = vy = 0.
            turn = info.get("turn", 0.)
            if "velocity" in info:
                vx, vy = info["velocity"]
            elif len(history) >= 2:
                dx = history[-1]["pos"][0] - history[-2]["pos"][0]
                dy = history[-1]["pos"][1] - history[-2]["pos"][1]
                angle = math.atan2(dy, dx) + turn * history[-1]["ticks"] * shot["interval"] * .5
                vx = info.get("speed", 0.) * math.cos(angle)
                vy = info.get("speed", 0.) * math.sin(angle)
            cases.append({**shot, "name": info.get("name"), "source": str(path),
                          "legacy_velocity": [vx, vy], "legacy_turn": turn, "fit": info.get("fit", 0)})
    inputs = args.output / "inputs.txt"
    with inputs.open("w", encoding="ascii") as stream:
        for index, row in enumerate(cases):
            values = [index, len(row["history"]), row["lead"], *row["legacy_velocity"], row["legacy_turn"],
                      row["fit"], *row["feet"][:2], *row["truth"][:2], row["interval"]]
            stream.write(" ".join(map(str, values)) + "\n")
            for point in row["history"]:
                stream.write(" ".join(map(str, [point["sim"], point["real"], *point["pos"][:2], int(point["ground"])])) + "\n")
    results = args.output / "results.txt"
    subprocess.run([str(args.runner.resolve()), str(inputs.resolve()), str(results.resolve())], check=True)
    evaluated = []
    for line in results.read_text(encoding="ascii").splitlines():
        index, applied, before, after, checks, old_error, new_error, reconstructed = line.split()
        row = cases[int(index)]
        evaluated.append({"source": row["source"], "session": row["session"], "target": row["target"],
                          "serial": row["serial"], "name": row["name"], "applied": bool(int(applied)),
                          "before": float(before), "after": float(after), "validation_checks": int(checks),
                          "validation_old_error": float(old_error), "validation_new_error": float(new_error),
                          "legacy_arc_reconstructed": bool(int(reconstructed))})
    assert len(evaluated) == len(cases)
    groups = {"all": summarize(evaluated)}
    for name in ("Kaise", "maxpro", "petryk", "lewai"):
        groups[name] = summarize([r for r in evaluated if (r["name"] or "").casefold() == name.casefold()])
    groups["latest_Maxpro"] = summarize([r for r in evaluated if (r["name"] or "").casefold() == "maxpro"
                                          and r["session"] == "2026-12-06 16:34:15"])
    report = {"metrics": "counterfactual XY error at the logged lead, not head-hit/kill percentages",
              "causal_selection": "Only received history is passed to the curve selector; later brackets grade the result.",
              "identity": "Names require matching observations before and after each shot; ambiguous cases remain unnamed.",
              "reference_limit": "Old start direction is reconstructed from the logged turn and last chord where vector telemetry is absent; current arc fits are reconstructed by C++ when consistent.",
              "groups": groups, "by_source": {str(path): summarize([row for row in evaluated if row["source"] == str(path)]) for path in args.logs},
              "rows": evaluated}
    (args.output / "report.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
    print(json.dumps(groups, indent=2))


if __name__ == "__main__":
    main()
