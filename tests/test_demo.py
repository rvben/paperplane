"""Documentation mode cannot use real weather or persistent device data."""

import os
import subprocess
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


class DemoTests(unittest.TestCase):
    def test_offline_data_and_fresh_storage(self):
        code = """
import json
from unittest.mock import patch
import server
from demo_data import weather
from render import weather_pages, pack
assert server.DEMO and server.SIMULATOR
assert server.LOCATION == "Demo forecast"
assert server.RUN != server.ROOT / "runtime/simulator"
assert not (server.RUN / "memo.wav").exists()
with patch("urllib.request.urlopen", side_effect=AssertionError("network forbidden")):
    data = server.fetch_weather()
assert data == weather()
assert not {"latitude", "longitude"}.intersection(data)
for frame in weather_pages(data, server.LOCATION, "Synthetic demo"):
    assert len(pack(frame)) == 30000
print(server.RUN)
"""
        env = dict(
            os.environ,
            PAPERPLANE_DEMO="1",
            PAPERPLANE_SIMULATOR="1",
            PAPERPLANE_MODEL="NOTE4",
        )
        result = subprocess.run(
            [sys.executable, "-c", code],
            check=False,
            cwd=ROOT / "companion",
            env=env,
            text=True,
            capture_output=True,
            timeout=10,
        )
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertFalse(
            Path(result.stdout.strip()).exists(),
            "Temporary demo storage must be cleaned",
        )

    def test_demo_refuses_hardware_mode(self):
        env = dict(os.environ, PAPERPLANE_DEMO="1", PAPERPLANE_SIMULATOR="0")
        result = subprocess.run(
            [sys.executable, "-c", "import server"],
            check=False,
            cwd=ROOT / "companion",
            env=env,
            text=True,
            capture_output=True,
            timeout=10,
        )
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("hardware is never opened", result.stderr)
