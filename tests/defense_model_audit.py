"""Reproduce the legacy model and audit its inputs against recorded opponents.

No game/client changes. No seed search or tuning to pass a percentage target.
The three predeclared seed ranges are disjoint. Results are conditional on the
legacy model's observational-to-causal mapping, not validated client gains.
"""
import argparse
import json
import statistics
from pathlib import Path
import re

from kaise_fast_air_monte_carlo import simulate, percentile


def collect(path, name, minimum_speed, latest_session):
    lines = path.read_text(encoding="utf-8", errors="replace").splitlines()
    if latest_session:
        start = max(i for i, line in enumerate(lines) if "==== Session" in line)
        lines = lines[start:]
    counts = {"intact": [0, 0], "broken": [0, 0]}
    for line in lines:
        match = re.search(r"SHOT AT ME -> (.*?) \(#\d+\).*?me: (\w+), speed (\d+)", line)
        if not match or match[1] != name or match[2] != "air" or int(match[3]) < minimum_speed:
            continue
        arm = "broken" if "(lagcomp BROKEN)" in line else "intact"
        counts[arm][0] += "| hit me |" in line
        counts[arm][1] += 1
    return counts


def evaluate(counts, runs):
    if any(total == 0 for hits, total in counts.values()):
        return {"status": "insufficient observations in both arms"}
    batches = []
    all_results = []
    for seed in (20261122, 20271122, 20281122):
        results = [simulate(seed + i, 360, 180, (counts["intact"], counts["broken"])) for i in range(runs)]
        baseline = statistics.mean(result[3] for result in results)
        adaptive = statistics.mean(result[4] for result in results)
        batches.append({"seed_start": seed, "seed_end": seed + runs - 1,
                        "baseline_incoming_hit_rate": baseline,
                        "adaptive_incoming_hit_rate": adaptive,
                        "relative_reduction_percent": 100 * (baseline - adaptive) / baseline})
        all_results.extend(results)
    baseline = statistics.mean(result[3] for result in all_results)
    adaptive = statistics.mean(result[4] for result in all_results)
    gains = [100 * result[0] for result in all_results]
    relative = 100 * (baseline - adaptive) / baseline
    return {"status": "conditional model only", "runs": len(all_results), "batches": batches,
            "baseline_incoming_hit_rate": baseline, "adaptive_incoming_hit_rate": adaptive,
            "relative_reduction_percent": relative,
            "run_distribution_90_percent_range_percentage_points": [percentile(gains, .05), percentile(gains, .95)],
            "conditional_model_reaches_20_percent": relative >= 20,
            "current_patch_combat_gain_measured": False}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--archive", type=Path, default=Path("logs/runtime/Compitator_Ware_Log.1.txt"))
    parser.add_argument("--recent", type=Path, default=Path("logs/runtime/Compitator_Ware_Log.txt"))
    parser.add_argument("--runs", type=int, default=2000)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    if not 1 <= args.runs <= 10000:
        parser.error("runs must be 1..10000 to keep seed ranges disjoint")
    cases = {}
    specifications = [("Kaise_legacy_air", args.archive, "Kaise", 0, False),
                      ("Kaise_940_plus_air", args.archive, "Kaise", 940, False),
                      ("NIGHT1717_940_plus_air", args.recent, "NIGHT1717", 940, True)]
    for label, path, name, speed, latest in specifications:
        counts = collect(path, name, speed, latest)
        result = evaluate(counts, args.runs)
        cases[label] = {"counts_hits_total": counts, **result}
        print(label, json.dumps(cases[label]), flush=True)
    report = {"cases": cases, "twenty_percent_current_patch_gain_verified": False,
              "limitations": [
                  "Baseline always chooses the broken arm, not the previous client policy.",
                  "Intact/broken state is not a randomized or verified cap-4/cap-14 treatment.",
                  "All incoming hits are modeled; production can learn head hits only.",
                  "Logged speed is sampled at event handling, not authoritative shot time.",
                  "Current patch changes waits/feedback; this model contains neither mechanism.",
                  "Ranges describe variation across simulated worlds, not confidence in a live improvement.",
                  "The historical Kaise samples are reused for reproduction, not held-out validation."]}
    args.output.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
