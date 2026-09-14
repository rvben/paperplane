"""Deployment settings must not leak into the portable demo."""

import json
import sys
import tempfile
import unittest
from pathlib import Path
from urllib.parse import parse_qs, urlsplit

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "companion"))
from settings import forecast_url, load_config


class SettingsTests(unittest.TestCase):
    def load(self, data, **kwargs):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "config.json"
            path.write_text(json.dumps(data))
            return load_config(path=path, **kwargs)

    def test_default_has_no_live_request(self):
        self.assertEqual(forecast_url(self.load({})), "")

    def test_demo_ignores_even_invalid_private_config(self):
        self.assertEqual(
            self.load({"private": "invalid"}, demo=True)["location"], "Demo forecast"
        )
        self.assertEqual(
            forecast_url(self.load({"latitude": 1, "longitude": 2}, demo=True)), ""
        )

    def test_forecast_encodes_configured_coordinates(self):
        config = self.load({"latitude": 0, "longitude": 0, "timezone": "UTC"})
        query = parse_qs(urlsplit(forecast_url(config, device=True)).query)
        self.assertEqual(query["latitude"], ["0"])
        self.assertEqual(query["longitude"], ["0"])
        self.assertEqual(query["timeformat"], ["unixtime"])

    def test_rejects_invalid_coordinates_and_urls(self):
        for data in (
            {"latitude": 1},
            {"latitude": True, "longitude": 0},
            {"latitude": 91, "longitude": 0},
            {"latitude": 0, "longitude": float("nan")},
            {"nfc_url": "http://example.org/"},
            {"nfc_url": "https://user:pass@example.org/"},
            {"nfc_url": "https://example.org/\n"},
            {"location": "x" * 25},
            {"unknown": 1},
        ):
            with self.subTest(data=data), self.assertRaises(ValueError):
                self.load(data)
