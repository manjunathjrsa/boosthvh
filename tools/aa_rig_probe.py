"""Inspect native head-box captures from AA_Model_Probe 1 (read-only).

Exports real native head OBBs, their world corners and modeled/native yaw
differences. Does not turn orientation differences into hit/miss percentages
or claim local cached bones are authoritative server hitboxes.
"""
import argparse
import itertools
import json
import math
from pathlib import Path


def inspect(record):
    if record.get("kind") != "native-client-cache":
        raise ValueError("expected a native client cache capture")
    low, high, matrix = record["min"], record["max"], record["matrix"]
    if len(low) != 3 or len(high) != 3 or len(matrix) != 12:
        raise ValueError("invalid head OBB dimensions")
    values = [*low, *high, *matrix, record["native_feet"],
              record["processing_estimate"], record["observer_estimate"]]
    if not all(math.isfinite(value) for value in values):
        raise ValueError("nonfinite native head box")
    if any(a > b for a, b in zip(low, high)):
        raise ValueError("reversed native head bounds")
    # Reject collapsed/invalid cached transforms rather than exporting a
    # plausible-looking synthetic head box.
    a, b, c, _, d, e, f, _, g, h, i, _ = matrix
    determinant = a * (e * i - f * h) - b * (d * i - f * g) + c * (d * h - e * g)
    if not .9 <= abs(determinant) <= 1.1:
        raise ValueError("nonrigid or invalid native bone matrix")
    corners = []
    for point in itertools.product(*zip(low, high)):
        corners.append([sum(matrix[row * 4 + col] * point[col] for col in range(3))
                        + matrix[row * 4 + 3] for row in range(3)])
    wrap = lambda value: (value + 180) % 360 - 180
    return {**record, "corners": corners,
            "center": [sum(point[axis] for point in corners) / 8 for axis in range(3)],
            "processing_native_yaw_error": abs(wrap(record["processing_estimate"] - record["native_feet"])),
            "observer_native_yaw_error": abs(wrap(record["observer_estimate"] - record["native_feet"]))}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    data = args.log.read_bytes()
    text = data.decode("utf-16" if data[:2] in (b"\xff\xfe", b"\xfe\xff") else "utf-8-sig", errors="replace")
    rows, rejected = [], 0
    for line in text.splitlines():
        if "AA RIG JSON -> " not in line:
            continue
        try:
            rows.append(inspect(json.loads(line.split("AA RIG JSON -> ", 1)[1])))
        except (ValueError, KeyError, TypeError):
            rejected += 1
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps({"native_client_captures": rows, "rejected": rejected,
                                      "authoritative_server_validation": False}, indent=2), encoding="utf-8")
    print(f"{len(rows)} native client head boxes exported; {rejected} rejected. Server geometry remains unverified.")


if __name__ == "__main__":
    main()
