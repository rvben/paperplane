import struct
import unittest
from tools.note4_monitor import decode


class TelemetryTests(unittest.TestCase):
    def test_wire_format_and_flags(self):
        result = decode(struct.pack('<BBBBHI', 1, 6, 100, 3, 4182, 123456))
        self.assertEqual(result, dict(page=6, volume=100, battery_mv=4182,
                                     battery_valid=True, charging=True,
                                     uptime_seconds=123456))

    def test_invalid_or_unknown_packet(self):
        for raw in (b'', bytes(11), struct.pack('<BBBBHI', 2, 0, 0, 0, 0, 0)):
            with self.assertRaises(ValueError):
                decode(raw)
