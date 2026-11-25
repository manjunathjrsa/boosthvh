"""Counterfactual evaluation of lead calibration on completed PREDICT CHECK rows.

This measures along-motion position error, not hit rate. It pairs a check with
the most recent PREDICT speed for that player slot and resets at each session.
"""
import math
import re
import sys


class Calibration:
    def __init__(self):
        self.bias = 0.0
        self.error = 0.0
        self.samples = 0

    def applied(self):
        return max(-2.5, min(2.5, self.bias)) if self.samples >= 6 and self.error <= 2.0 else 0.0

    def observe(self, along, side, speed, interval):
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
        self.samples = min(self.samples + 1, 1000)
        return True


def evaluate(path):
    speeds, calibration = {}, {}
    before, after, active, eligible = [], [], 0, 0
    for line in open(path, encoding="utf-8", errors="replace"):
        if "==== Session " in line:
            speeds, calibration = {}, {}
            continue
        prediction = re.search(r"PREDICT\s+-> #(\d+).*?speed (\d+)", line)
        if prediction:
            speeds[int(prediction[1])] = float(prediction[2])
            continue
        check = re.search(r"PREDICT CHECK -> #(\d+).*?along his motion ([+-]?\d+).*?sideways ([+-]?\d+)", line)
        if not check:
            continue
        slot, along, side = int(check[1]), float(check[2]), float(check[3])
        speed = speeds.get(slot, 0.0)
        state = calibration.setdefault(slot, Calibration())
        correction = state.applied() * speed * 0.01
        before.append(abs(along))
        after.append(abs(along - correction))
        active += correction != 0.0
        eligible += state.observe(along, side, speed, 0.01)
    changed = [(a, b) for a, b in zip(before, after) if a != b]
    print(path)
    print(f"checks={len(before)} eligible_feedback={eligible} calibration_active={active}")
    if before:
        print(f"all mean absolute along error: {sum(before)/len(before):.2f} -> {sum(after)/len(after):.2f} units")
    if changed:
        print(f"active-only mean absolute along error: {sum(a for a, _ in changed)/len(changed):.2f} -> {sum(b for _, b in changed)/len(changed):.2f} units")


for argument in sys.argv[1:]:
    evaluate(argument)
