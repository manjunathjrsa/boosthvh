"""Validation for bone transforms in client geometry captures."""

import math


def validate_bone_matrix(matrix):
    if len(matrix) != 12 or not all(math.isfinite(value) for value in matrix):
        raise ValueError("invalid bone matrix")

    # Match the native diagnostic's orthonormality tolerance for rounded captures.
    columns = [matrix[axis::4] for axis in range(3)]
    for axis, column in enumerate(columns):
        for other in range(axis + 1):
            dot = sum(a * b for a, b in zip(column, columns[other]))
            expected = 1.0 if axis == other else 0.0
            if abs(dot - expected) > 0.001:
                raise ValueError("nonrigid bone matrix")
