"""Synthetic cart position (game units) and turntable heading (degrees)."""
from collections import defaultdict
from math import ceil
from random import Random
from statistics import mean

from turntable_animation import wrap


FPS = 60
HORIZONS = (1 / FPS, 0.050, 0.100, 0.190)


def trace(seed):
    motion = Random(seed)
    noise = Random(seed + 100000)
    clock = Random(seed + 200000)
    x, yaw = 0.0, 176.0
    rows = []
    speed = motion.uniform(100, 300)
    spin = motion.uniform(40, 120)
    for phase, sign in (("steady", 1), ("stop", 0), ("steady", 1),
                        ("reverse", -1), ("stop", 0)):
        for age in range(motion.randint(30, 75)):
            rows.append((x, yaw, x + noise.gauss(0, 0.75),
                         wrap(yaw + noise.gauss(0, 1.5)),
                         clock.uniform(-0.004, 0.004), phase, age))
            x += sign * speed / FPS
            yaw += sign * spin / FPS
    return rows


def replay(rows, jitter, span):
    # Unwrap observations once so a crossing at 180 degrees has a small slope.
    observations = []
    for i, (_, _, x, yaw, offset, _, _) in enumerate(rows):
        if observations:
            previous_yaw = observations[-1][2]
            yaw = previous_yaw + wrap(yaw - previous_yaw)
        observations.append((i / FPS + (offset if jitter else 0), x, yaw))

    for i in range(6, len(rows) - ceil(max(HORIZONS) * FPS)):
        now, x, yaw = observations[i]
        then, old_x, old_yaw = observations[i - span]
        elapsed = now - then
        for horizon in HORIZONS:
            # Forecast for an absolute deadline on the reference clock.
            lead = i / FPS + horizon - now
            scale = lead / elapsed if span else 0
            estimate_x = x + scale * (x - old_x)
            estimate_yaw = yaw + scale * (yaw - old_yaw)
            frames = horizon * FPS
            whole = int(frames)
            fraction = frames - whole
            a, b = rows[i + whole:i + whole + 2]
            ref_x = a[0] + fraction * (b[0] - a[0])
            ref_yaw = a[1] + fraction * (b[1] - a[1])
            # At a discontinuity, label by the motion at the forecast deadline.
            phase = a[5] if a[6] < ceil(frames) + 8 else "steady"
            yield horizon, phase, abs(estimate_x - ref_x), abs(wrap(estimate_yaw - ref_yaw))


def train():
    traces = [trace(seed) for seed in range(24)]
    def score(span):
        # Select on long-horizon position MAE, equally weighting both clocks.
        return mean(dx for rows in traces for jitter in (False, True)
                    for h, _, dx, _ in replay(rows, jitter, span) if h == 0.190)
    return min((2, 3, 4, 5, 6), key=score)


def summary(values):
    values = sorted(values)
    return f"{mean(values):.2f}/{values[ceil(0.95 * len(values)) - 1]:.2f}"


def main():
    span = train()
    traces = [trace(seed) for seed in range(3000, 3100)]
    print(f"Selected displacement window: {span} frames. 100 held-out traces.")
    print("Clock   method   horizon(ms) phase     position(mean/p95) yaw(mean/p95)")
    for jitter in (False, True):
        for name, window in (("hold", 0), ("velocity", 1), ("window", span)):
            groups = defaultdict(lambda: ([], []))
            for rows in traces:
                for horizon, phase, dx, dyaw in replay(rows, jitter, window):
                    for label in ("all", phase):
                        positions, angles = groups[horizon, label]
                        positions.append(dx)
                        angles.append(dyaw)
            for (horizon, phase), (positions, angles) in sorted(groups.items()):
                print(f"{'jitter' if jitter else 'exact':7} {name:8} {1000*horizon:8.2f} "
                      f"{phase:8} {summary(positions):>17} {summary(angles):>14}")


if __name__ == "__main__":
    main()
