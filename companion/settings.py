"""Local-only deployment settings. Demo mode never reads this configuration."""

import json
import math
import os
from pathlib import Path
from urllib.parse import urlencode, urlsplit
from zoneinfo import ZoneInfo

ROOT = Path(__file__).resolve().parents[1]
DEFAULTS = {
    "location": "Local weather",
    "latitude": None,
    "longitude": None,
    "timezone": "UTC",
    "nfc_url": "https://www.openstreetmap.org/",
}


def load_config(*, demo=False, path=None):
    config = dict(DEFAULTS)
    if demo:
        config["location"] = "Demo forecast"
        return config
    path = Path(
        path or os.environ.get("PAPERPLANE_CONFIG", ROOT / "paperplane.local.json")
    )
    if path.exists():
        data = json.loads(path.read_text())
        if not isinstance(data, dict) or set(data) - set(DEFAULTS):
            raise ValueError("Unknown configuration keys; see config.example.json")
        config.update(data)
    label = config["location"]
    if (
        not isinstance(label, str)
        or not 1 <= len(label) <= 24
        or not label.isascii()
        or not label.isprintable()
    ):
        raise ValueError("Location label must be 1–24 printable ASCII characters")
    lat, lon = config["latitude"], config["longitude"]
    if (lat is None) != (lon is None):
        raise ValueError("Set both latitude and longitude, or leave both null")
    for name, value, bound in (("latitude", lat, 90), ("longitude", lon, 180)):
        if value is not None and (
            type(value) not in (int, float)
            or not math.isfinite(value)
            or abs(value) > bound
        ):
            raise ValueError(f"Invalid {name}")
    if not isinstance(config["timezone"], str):
        raise TypeError("Timezone must be an IANA timezone name")
    ZoneInfo(config["timezone"])
    url = config["nfc_url"]
    if (
        not isinstance(url, str)
        or not url.isascii()
        or len(url) > 200
        or any(ord(c) <= 32 for c in url)
    ):
        raise ValueError("NFC URL must be an ASCII HTTPS URL up to 200 characters")
    parsed = urlsplit(url)
    if (
        parsed.scheme != "https"
        or not parsed.hostname
        or parsed.username
        or parsed.password
    ):
        raise ValueError("NFC URL must use HTTPS without embedded credentials")
    return config


def forecast_url(config, *, device=False):
    if config["latitude"] is None:
        return ""
    query = {
        "latitude": config["latitude"],
        "longitude": config["longitude"],
        "timezone": config["timezone"],
        "current": "temperature_2m,apparent_temperature,wind_speed_10m,weather_code",
    }
    if device:
        query.update(
            hourly="precipitation_probability", forecast_hours=12, timeformat="unixtime"
        )
    else:
        query.update(
            hourly="temperature_2m,precipitation_probability,precipitation",
            daily="temperature_2m_max,temperature_2m_min,sunrise,sunset",
            forecast_days=3,
        )
    return "https://api.open-meteo.com/v1/forecast?" + urlencode(query)
