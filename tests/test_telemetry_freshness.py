"""Bluetooth readings must expire and tolerate a writer appending a log line."""

import json
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "companion"))
from telemetry import bluetooth_reading


class FreshnessTests(unittest.TestCase):
    def test_live_stale_failed_and_partial_records(self):
        row = {
            "event": "reading",
            "observed_at": "2026-01-01T00:00:00+00:00",
            "battery_mv": 4100,
            "battery_valid": True,
            "charging": False,
            "uptime_seconds": 100,
            "page": 0,
            "volume": 100,
        }
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "monitor.jsonl"
            self.assertIsNone(bluetooth_reading(path, 1767225605))
            path.write_text(json.dumps(row) + "\n")
            self.assertEqual(bluetooth_reading(path, 1767225605)["battery_mv"], 4100)
            self.assertIsNone(bluetooth_reading(path, 1767225630))
            with path.open("a") as out:
                out.write('{"event":')
            self.assertEqual(bluetooth_reading(path, 1767225605)["volume"], 100)
            path.write_text(
                json.dumps({"event": "unavailable", "observed_at": row["observed_at"]})
                + "\n"
            )
            self.assertIsNone(bluetooth_reading(path, 1767225605))
