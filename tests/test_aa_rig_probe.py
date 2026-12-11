import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import aa_rig_probe as probe


class NativeRigProbe(unittest.TestCase):
    def fixture(self):
        # Synthetic geometry tests the exporter only; never native validation.
        return {"kind": "native-client-cache", "min": [-1, -2, -3], "max": [1, 2, 3],
                "matrix": [0, -1, 0, 10, 1, 0, 0, 20, 0, 0, 1, 30],
                "native_feet": 179, "processing_estimate": -179, "observer_estimate": 0}

    def test_rotated_box(self):
        record = probe.inspect(self.fixture())
        self.assertEqual(record["center"], [10, 20, 30])
        self.assertEqual(record["processing_native_yaw_error"], 2)
        self.assertIn([12, 19, 27], record["corners"])

    def test_invalid_cache(self):
        record = self.fixture()
        record["matrix"] = [0] * 12
        with self.assertRaises(ValueError):
            probe.inspect(record)

    def test_rejects_zero_volume_head_box(self):
        record = self.fixture()
        record["max"][2] = record["min"][2]
        with self.assertRaises(ValueError):
            probe.inspect(record)

    def test_rejects_nonrigid_matrices_with_unit_determinants(self):
        for matrix in ([1, 1, 0, 10, 0, 1, 0, 20, 0, 0, 1, 30],
                       [2, 0, 0, 10, 0, 0.5, 0, 20, 0, 0, 1, 30],
                       [1, 0.02, 0, 10, 0, 1, 0, 20, 0, 0, 1, 30]):
            with self.subTest(matrix=matrix), self.assertRaises(ValueError):
                probe.inspect(dict(self.fixture(), matrix=matrix))

    def test_accepts_rounded_rotation(self):
        record = dict(self.fixture(), matrix=[0.707107, -0.707107, 0, 10,
                                              0.707107, 0.707107, 0, 20,
                                              0, 0, 1, 30])
        self.assertEqual(probe.inspect(record)["center"], [10, 20, 30])

    def test_does_not_accept_synthetic_as_native(self):
        record = self.fixture()
        record["kind"] = "modeled-head"
        with self.assertRaises(ValueError):
            probe.inspect(record)
