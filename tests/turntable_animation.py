"""Compare offline turntable animation filters. Run with python tests/turntable_animation.py."""

import math
import random
from statistics import mean


def wrap(angle):
    return (angle + 180) % 360 - 180


def synthetic_trace(seed):
    """Pairs of noisy current observations and clean next-frame headings."""
    rng = random.Random(seed)
    pose = rng.uniform(165, 180)
    turn = rng.uniform(45, 120)
    for segment, rate in enumerate((0, turn, -turn, 0, turn, 0)):
        duration = rng.randint(60, 160)
        for frame in range(duration):
            dt = rng.uniform(1 / 75, 1 / 45)
            sample = wrap(pose + rng.gauss(0, 1.5))
            velocity = rate
            if segment == 4:
                velocity *= 1 + 0.65 * math.sin(2 * math.pi * frame / duration)
            next_pose = wrap(pose + velocity * dt)
            transition = segment > 0 and frame < 8
            yield sample, dt, pose, next_pose, transition
            pose = next_pose


def evaluate(trace, seconds, baseline=False):
    displayed = previous_sample = previous_dt = None
    speed = 0.0
    trend = 0.0
    current_errors, forecast_errors, transition_errors = [], [], []
    for sample, dt, current, upcoming, transition in trace:
        if previous_sample is None:
            displayed = sample
        elif baseline:
            # Reproduce the original 80 ms filter, including its gain timing.
            gain = -math.expm1(-dt / seconds)
            measured_speed = wrap(sample - previous_sample) / previous_dt
            speed += gain * (measured_speed - speed)
            displayed = wrap(displayed + speed * previous_dt)
            displayed = wrap(displayed + gain * wrap(sample - displayed))
        else:
            # Correct both angle and velocity from the same observation residual.
            prior = wrap(displayed + speed * previous_dt)
            residual = wrap(sample - prior)
            trend += -math.expm1(-previous_dt / 0.055) * (residual - trend)
            response = seconds / (1 + abs(trend) / 1.5)
            gain = -math.expm1(-previous_dt / response)
            displayed = wrap(prior + gain * (2 - gain) * residual)
            speed += gain ** 2 * residual / previous_dt

        forecast = wrap(displayed + speed * dt)
        error = abs(wrap(forecast - upcoming))
        current_errors.append(abs(wrap(displayed - current)))
        forecast_errors.append(error)
        if transition:
            transition_errors.append(error)
        previous_sample, previous_dt = sample, dt
    return current_errors, forecast_errors, transition_errors


def metrics(traces, seconds, baseline=False):
    displayed, forecast, transitions = [], [], []
    for trace in traces:
        current, upcoming, changed = evaluate(trace, seconds, baseline)
        displayed.extend(current)
        forecast.extend(upcoming)
        transitions.extend(changed)
    tail = sorted(transitions)[math.ceil(0.95 * len(transitions)) - 1]
    return mean(displayed), mean(forecast), mean(transitions), tail


def main():
    training = [list(synthetic_trace(seed)) for seed in range(24)]
    validation = [list(synthetic_trace(seed)) for seed in range(1000, 1100)]
    # Give the short transitions equal weight with overall forecast accuracy.
    def score(seconds):
        _, forecast, transition, _ = metrics(training, seconds)
        return (forecast + transition) / 2

    best = min((0.020, 0.030, 0.040, 0.050, 0.060, 0.080, 0.100), key=score)
    print(f"Selected filter time: {best * 1000:.0f} ms")
    print("Held-out absolute errors in degrees; transition = first 8 frames after a change")
    print("Filter       displayed mean   forecast mean   transition mean   transition p95")
    for name, seconds, baseline in (("Previous", 0.080, True), ("New", best, False)):
        values = metrics(validation, seconds, baseline)
        print(f"{name:10}" + "".join(f"{value:16.2f}" for value in values))


if __name__ == "__main__":
    main()
