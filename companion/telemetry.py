"""Read the independent Bluetooth monitor without presenting stale data as live."""

import json
from datetime import datetime
from time import time


def bluetooth_reading(path, now=None):
    try:
        with path.open("rb") as source:
            source.seek(0, 2)
            source.seek(max(0, source.tell() - 4096))
            tail = source.read()
        # Ignore an in-progress final write.
        lines = tail.split(b"\n")[:-1]
        if not lines:
            return None
        row = json.loads(lines[-1])
        age = (time() if now is None else now) - datetime.fromisoformat(
            row["observed_at"]
        ).timestamp()
        if row.get("event") != "reading" or not 0 <= age <= 25:
            return None
        return {
            key: row[key]
            for key in (
                "battery_mv",
                "battery_valid",
                "charging",
                "uptime_seconds",
                "page",
                "volume",
                "observed_at",
            )
        }
    except (OSError, ValueError, KeyError, TypeError):
        return None
