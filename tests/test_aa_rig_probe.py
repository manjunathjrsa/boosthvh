import importlib.util
import unittest
from pathlib import Path

spec = importlib.util.spec_from_file_location("aa_rig_probe", Path(__file__).resolve().parents[1] / "tools/aa_rig_probe.py")
probe = importlib.util.module_from_spec(spec)
spec.loader.exec_module(probe)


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

    def test_does_not_accept_synthetic_as_native(self):
        record = self.fixture()
        record["kind"] = "modeled-head"
        with self.assertRaises(ValueError):
            probe.inspect(record)
