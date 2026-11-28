"""Offline audit and counterfactual replay for the recorded Kaise exchange.

The replay can evaluate rules from fields already recorded in the log. It does
not invent server hitboxes or convert reconstructed position error into hits.
"""
from collections import Counter, defaultdict
import argparse
import math
import random
import re
import statistics


def percentile(values, fraction):
    ordered = sorted(values)
    return ordered[round((len(ordered) - 1) * fraction)] if ordered else None


def wilson(successes, total, z=1.96):
    if total == 0:
        return (0.0, 0.0)
    p = successes / total
    denominator = 1.0 + z * z / total
    center = (p + z * z / (2.0 * total)) / denominator
    radius = z * math.sqrt(p * (1.0 - p) / total + z * z / (4.0 * total * total)) / denominator
    return center - radius, center + radius


class LeadCalibration:
    def __init__(self):
        self.bias = 0.0
        self.error = 0.0
        self.samples = 0

    def applied(self):
        if self.samples < 6 or self.error > 2.0:
            return 0.0
        return max(-2.5, min(2.5, self.bias))

    def observe(self, along, side, speed, interval=0.01):
        if speed < 100.0 or abs(side) > abs(along) * 1.5 + 8.0:
            return False
        sample = max(-4.0, min(4.0, along / (speed * interval)))
        gain = 0.35 if self.samples < 4 else 0.15
        if self.samples == 0:
            self.bias, self.error = sample, 0.0
        else:
            residual = sample - self.bias
            self.bias += gain * residual
            self.error += gain * (abs(residual) - self.error)
        self.samples += 1
        return True


def main(path, seed):
    lines = open(path, encoding="utf-8", errors="replace").read().splitlines()
    named = [i for i, line in enumerate(lines) if "Kaise (#2)" in line]
    if not named:
        raise SystemExit("No Kaise (#2) rows found")
    first, last = min(named), max(named)
    window = lines[first:last + 1]

    outgoing = Counter()
    record_ages = Counter()
    incoming = Counter()
    incoming_context = defaultdict(Counter)
    hurt_groups = Counter()
    deaths = Counter()
    pings = []
    outgoing_sequence = []

    for line in window:
        if "MY SHOT" in line and "Kaise (#2)" in line:
            if "| HIT " in line:
                outcome = "hit"
            elif "MISS (prediction)" in line:
                outcome = "miss_prediction"
            elif "MISS (record timing)" in line:
                outcome = "miss_record_timing"
            elif "UNREGISTERED" in line:
                outcome = "unregistered"
            else:
                outcome = "other"
            outgoing[outcome] += 1
            hitgroup = None
            group = re.search(r"\| HIT ([a-z ]+),", line)
            if group:
                hitgroup = group[1]
            outgoing_sequence.append((outcome, hitgroup))
            age = re.search(r"lag record (\d+) back", line)
            record_ages[int(age[1]) if age else -1] += 1
            ping = re.search(r"ping (\d+) ms", line)
            if ping:
                pings.append(int(ping[1]))
        elif "SHOT AT ME" in line and "Kaise (#2)" in line:
            result = "hit" if "| hit me |" in line else "miss"
            incoming[result] += 1
            lag = "broken" if "lagcomp BROKEN" in line else "intact"
            move = "air" if "me: air" in line else "standing"
            incoming_context[(lag, move)][result] += 1
        elif "HURT BY" in line and "Kaise (#2)" in line:
            hitgroup = re.search(r"\| ([a-z ]+), \d+ dmg", line)
            hurt_groups[hitgroup[1] if hitgroup else "unknown"] += 1
        elif "KILLED BY" in line and "Kaise (#2)" in line:
            deaths["head" if "headshot" in line else "body"] += 1

    # Pair each completed check with the latest model diagnostics for slot 2.
    latest_speed = 0.0
    latest_turn = 0.0
    checks = []
    calibration = LeadCalibration()
    for line in window:
        prediction = re.search(r"PREDICT\s+-> #2.*?speed (\d+), turn ([+-]?\d+)", line)
        if prediction:
            latest_speed, latest_turn = float(prediction[1]), float(prediction[2])
            continue
        check = re.search(
            r"PREDICT CHECK -> #2.*?predicted (\d+), real (\d+).*?feet were (\d+) units off "
            r"\(along his motion ([+-]?\d+), sideways ([+-]?\d+), up ([+-]?\d+)\).*?bullet passed (\d+) units",
            line,
        )
        if not check:
            continue
        predicted, real, size, along, side, up, bullet = map(float, check.groups())
        applied = calibration.applied()
        corrected_along = along - applied * latest_speed * 0.01
        checks.append({
            "predicted_packets": predicted,
            "real_packets": real,
            "position_error": size,
            "along_before": abs(along),
            "along_after": abs(corrected_along),
            "side": side,
            "up": up,
            "bullet_miss": bullet,
            "speed": latest_speed,
            "turn": latest_turn,
            "calibration": applied,
        })
        calibration.observe(along, side, latest_speed)

    # Posterior predictive range for another exchange of the same length. This
    # describes sampling uncertainty around the observed defense; it assumes no
    # causal improvement from secure entropy because the log cannot show that.
    rng = random.Random(seed)
    simulated_hits = []
    total_incoming = sum(incoming.values())
    for _ in range(50000):
        probability = rng.betavariate(incoming["hit"] + 1, incoming["miss"] + 1)
        simulated_hits.append(sum(rng.random() < probability for _ in range(total_incoming)))

    hit_low, hit_high = wilson(outgoing["hit"], sum(outgoing.values()))
    defense_low, defense_high = wilson(incoming["hit"], total_incoming)
    position_errors = [row["position_error"] for row in checks]
    before = [row["along_before"] for row in checks]
    after = [row["along_after"] for row in checks]
    active = [row for row in checks if row["calibration"] != 0.0]

    # Replay the current pitch-arm evidence policy while treating every printed
    # 179.91 value as the same quantized cluster. Historical outcomes after the
    # switch are not reused as outcomes for the alternate pitch.
    pitch_bodies = 0
    pitch_switch_shot = None
    for shot_number, (outcome, hitgroup) in enumerate(outgoing_sequence, 1):
        if pitch_switch_shot is not None:
            continue
        if outcome == "hit" and hitgroup in ("chest", "stomach"):
            pitch_bodies += 1
            if pitch_bodies >= 3:
                pitch_switch_shot = shot_number
    post_switch_contacts = sum(
        outcome == "hit" for outcome, _ in outgoing_sequence[pitch_switch_shot or len(outgoing_sequence):]
    )

    print("Kaise offline replay")
    print(f"source lines: {first + 1}-{last + 1}")
    print(f"outgoing: {sum(outgoing.values())} {dict(outgoing)}")
    print(f"outgoing hit rate: {outgoing['hit']/sum(outgoing.values()):.1%} "
          f"(95% Wilson {hit_low:.1%}-{hit_high:.1%})")
    print(f"record use: {dict(record_ages)} (-1 means no logged lag record)")
    print(f"ping median: {statistics.median(pings):.0f} ms")
    print(f"prediction checks: {len(checks)}, packet count right: "
          f"{sum(row['predicted_packets'] == row['real_packets'] for row in checks)}/{len(checks)}")
    print(f"position error median/p95: {statistics.median(position_errors):.1f}/{percentile(position_errors, .95):.1f} units")
    print(f"lead calibration mean absolute along error: {statistics.mean(before):.2f} -> {statistics.mean(after):.2f} units")
    print(f"lead calibration active on {len(active)}/{len(checks)} checks; final applied correction {calibration.applied():+.2f} ticks")
    if pitch_switch_shot is not None:
        print(f"quantized pitch replay: switch +90 -> -90 after shot {pitch_switch_shot}; "
              f"retain the learned arm for {len(outgoing_sequence)-pitch_switch_shot} later shots")
        print(f"post-switch historical contact opportunities: {post_switch_contacts} (counterfactual hitgroups unknown)")
        for conversion in (0.10, 0.25, 0.50):
            kill_chance = 1.0 - (1.0 - conversion) ** post_switch_contacts
            print(f"  scenario only: if corrected pitch converts {conversion:.0%} of those contacts to head, "
                  f"chance of at least one head = {kill_chance:.1%}")
    print(f"incoming: {total_incoming} {dict(incoming)}")
    print(f"incoming hit rate: {incoming['hit']/total_incoming:.1%} "
          f"(95% Wilson {defense_low:.1%}-{defense_high:.1%})")
    for context, counts in sorted(incoming_context.items()):
        total = sum(counts.values())
        print(f"  {context[0]}, {context[1]}: {counts['hit']}/{total} hit ({counts['hit']/total:.1%})")
    print(f"hurt events: {dict(hurt_groups)}; deaths: {dict(deaths)}")
    print(f"same-rate posterior replay ({total_incoming} incoming shots): median {statistics.median(simulated_hits):.0f} hits, "
          f"90% range {percentile(simulated_hits, .05)}-{percentile(simulated_hits, .95)}")
    fast_intact = incoming_context[("intact", "air")]
    fast_broken = incoming_context[("broken", "air")]
    intact_rate = fast_intact["hit"] / sum(fast_intact.values())
    broken_rate = fast_broken["hit"] / sum(fast_broken.values())
    # The matching C++ policy simulation selected cap 4 on 80% of its final
    # blocks when fed these rounded Kaise rates (25% versus 37%).
    short_share = 0.80
    projected_rate = short_share * intact_rate + (1.0 - short_share) * broken_rate
    print(f"fast-air policy model: 80% short/intact selection projects {projected_rate:.1%} hits "
          f"versus {broken_rate:.1%} if always broken ({(broken_rate-projected_rate)*100:.1f} percentage-point reduction)")
    print("conclusions:")
    print("- The new lead calibration is safe but not a meaningful Kaise improvement in this replay.")
    print("- Quantization-aware pitch memory preserves the -90 candidate selected by repeated chest hits; the log cannot prove which later shots become heads.")
    print("- The two-record backtrack change has no counterfactual effect here because Kaise shots used no logged lag record.")
    print("- Secure anti-aim entropy preserves the same random distribution; this log cannot show whether Kaise exploited the old generator.")
    print("- The new 940+ u/s contextual break-lag learner addresses a real missing choice; its projected defense gain is model-based and the Kaise sample is small.")
    print("- Current heading filtering cannot be replayed exactly because the log lacks the raw per-update position series.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log")
    parser.add_argument("--seed", type=int, default=20261122)
    arguments = parser.parse_args()
    main(arguments.log, arguments.seed)
