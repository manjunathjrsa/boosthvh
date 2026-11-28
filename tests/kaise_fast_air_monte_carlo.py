"""Conditional Monte Carlo model, not validation of client combat gains.

Historical filename: this is an ALL-SPEED AIRBORNE scenario, not a fast-air test.
Observed Kaise counts are used as beta posteriors rather than fixed rates:
intact 2/8, broken 10/27 (all airborne speeds, not restricted to 940+).
Actual 940+ counts are intact 0/2 and broken 9/24; the intact sample cannot
establish a defensive improvement. Use kaise_offline_simulation.py for the audit.
The baseline always uses the broken arm, not the previous client build.
The adaptive policy approximates exploration and posterior draws. Mapping
observed intact/broken records to chosen choke caps is an unverified assumption;
these are all-hit rates, while the client can learn head-hit rates instead.
"""
import argparse
import math
import random
import statistics


def percentile(values, fraction):
    ordered = sorted(values)
    return ordered[round((len(ordered) - 1) * fraction)]


def select_arm(rng, shots, hits, pool_shots, pool_hits):
    untried = 0 if shots[0] < 8 else (1 if shots[1] < 8 else -1)
    if untried != -1 and rng.randrange(3) == 0:
        return untried
    best_arm, best_rate = 0, float("inf")
    for arm in range(2):
        pool_prior = min(.999, max(.001, (pool_hits[arm] + 2.0) / (pool_shots[arm] + 10.0)))
        total = shots[arm] + 10.0
        mean = min(.999, max(.001, (hits[arm] + pool_prior * 10.0) / total))
        sampled = mean + math.sqrt(mean * (1.0 - mean) / (total + 1.0)) * rng.gauss(0.0, 1.0)
        if sampled < best_rate:
            best_arm, best_rate = arm, sampled
    return best_arm


def fade(shots, hits, maximum):
    if sum(shots) > maximum:
        for arm in range(2):
            shots[arm] *= .5
            hits[arm] *= .5


def simulate(seed, blocks, evaluation_blocks, observed=((2, 8), (10, 27))):
    rng = random.Random(seed)
    # Observational rates treated as stationary arm outcomes for this model.
    # They are not counterfactual server hitboxes or randomized interventions.
    if not 0 < evaluation_blocks <= blocks:
        raise ValueError("evaluation blocks must be between 1 and blocks")
    if len(observed) != 2 or any(not 0 <= hits <= total or total <= 0 for hits, total in observed):
        raise ValueError("both observed arms require valid nonempty counts")
    true_rate = [rng.betavariate(hits + 1, total - hits + 1) for hits, total in observed]
    shots, hits = [0.0, 0.0], [0.0, 0.0]
    pool_shots, pool_hits = [0.0, 0.0], [0.0, 0.0]
    adaptive_hits = adaptive_shots = baseline_hits = 0
    selected_short = selected_blocks = 0
    for block in range(blocks):
        arm = select_arm(rng, shots, hits, pool_shots, pool_hits)
        if block >= blocks - evaluation_blocks:
            selected_short += arm == 0
            selected_blocks += 1
        for _ in range(3):
            hit = rng.random() < true_rate[arm]
            shots[arm] += 1
            hits[arm] += hit
            pool_shots[arm] += 1
            pool_hits[arm] += hit
            if block >= blocks - evaluation_blocks:
                adaptive_shots += 1
                adaptive_hits += hit
                baseline_hits += rng.random() < true_rate[1]
        fade(shots, hits, 80.0)
        fade(pool_shots, pool_hits, 120.0)
    adaptive_rate = adaptive_hits / adaptive_shots
    baseline_rate = baseline_hits / adaptive_shots
    return baseline_rate - adaptive_rate, selected_short / selected_blocks, true_rate, baseline_rate, adaptive_rate


def main(runs, blocks, evaluation_blocks, seed, target_relative):
    print("CONDITIONAL MODEL ONLY: all airborne speeds (2/8 vs 10/27), not the 940+ cohort; always-broken baseline; not a client A/B test.")
    results = [simulate(seed + run, blocks, evaluation_blocks) for run in range(runs)]
    gains = [result[0] for result in results]
    short = [result[1] for result in results]
    baseline = statistics.mean(result[3] for result in results)
    adaptive = statistics.mean(result[4] for result in results)
    relative = (baseline - adaptive) / baseline if baseline > 0.0 else 0.0
    print(f"runs={runs}, blocks/run={blocks}, evaluated final blocks={evaluation_blocks}")
    print(f"mean modeled all-speed airborne hit-rate reduction: {statistics.mean(gains)*100:.2f} percentage points")
    print(f"median reduction: {statistics.median(gains)*100:.2f} points")
    print(f"90% interval: {percentile(gains,.05)*100:.2f} to {percentile(gains,.95)*100:.2f} points")
    print(f"runs reaching at least 5 points: {sum(g >= .05 for g in gains)/runs:.1%}")
    print(f"mean short-arm selection: {statistics.mean(short):.1%}")
    print(f"mean baseline/adaptive hit rate: {baseline:.2%} -> {adaptive:.2%}")
    print(f"mean relative hit-rate reduction: {relative:.2%}")
    # Predeclared acceptance criterion: expected improvement, not every noisy run.
    accepted = relative >= target_relative if target_relative is not None else statistics.mean(gains) >= .05
    criterion = f"relative >= {target_relative:.0%}" if target_relative is not None else "mean >= 5 points"
    print(f"scenario threshold ({criterion}): {'PASS' if accepted else 'FAIL'}; no measured gameplay gain")
    raise SystemExit(0 if accepted else 1)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--runs", type=int, default=2000)
    parser.add_argument("--blocks", type=int, default=360)
    parser.add_argument("--evaluation-blocks", type=int, default=180)
    parser.add_argument("--seed", type=int, default=20261122)
    parser.add_argument("--target-relative", type=float)
    args = parser.parse_args()
    main(args.runs, args.blocks, args.evaluation_blocks, args.seed, args.target_relative)
