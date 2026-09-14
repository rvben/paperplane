"""Portable durability and forecast validation checks."""

import subprocess
import unittest
from pathlib import Path

BINARY = (
    Path(__file__).resolve().parents[1] / "simulator/build/paperplane-feature-checks"
)


class FeatureTests(unittest.TestCase):
    @unittest.skipUnless(BINARY.exists(), "Build the simulator feature checks first")
    def test_interrupted_memo_save_and_invalid_forecast(self):
        subprocess.run([str(BINARY)], check=True, timeout=10)
