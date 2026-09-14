"""Synthetic, location-free input for documentation and offline demos."""

from datetime import datetime, timedelta

LOCATION = "Demo forecast"


def weather():
    # Match the forecast API's local, offset-free display timestamps.
    start = datetime(2026, 6, 15, 9)  # noqa: DTZ001
    return {
        "current": {
            "time": start.isoformat(timespec="minutes"),
            "temperature_2m": 21,
            "apparent_temperature": 20,
            "weather_code": 2,
            "wind_speed_10m": 12,
        },
        "hourly": {
            "time": [
                (start + timedelta(hours=i)).isoformat(timespec="minutes")
                for i in range(8)
            ],
            "precipitation_probability": [10, 15, 20, 55, 75, 60, 30, 10],
        },
        "daily": {
            "temperature_2m_max": [23],
            "temperature_2m_min": [14],
            "sunset": ["2026-06-15T21:30"],
        },
    }
