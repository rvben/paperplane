import json
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "companion"))
from render import *


class FrameTests(unittest.TestCase):
    def test_vendor_color_wire_order(self):
        im, _ = canvas()
        im.putdata([0, 1, 2, 3] * 30000)
        self.assertEqual(pack(im), bytes([0b00011011]) * 30000)

    def test_round_trip_all_pixels(self):
        im = art(12)
        self.assertEqual(pack(unpack(pack(im))), pack(im))

    def test_reject_invalid_length(self):
        with self.assertRaises(ValueError):
            unpack(bytes(29999))

    def test_synthetic_forecast_render(self):
        from demo_data import weather
        for im in weather_pages(weather()):
            self.assertEqual(len(pack(im)), 30000)
            self.assertLessEqual(set(im.getdata()), {0, 1, 2, 3})

    def test_photo_is_only_four_pigments(self):
        im = Image.new("RGB", (40, 80), (30, 180, 120))
        result = convert_image(im)
        self.assertEqual(result.size, (400, 300))
        self.assertLessEqual(set(result.getdata()), {0, 1, 2, 3})


if __name__ == "__main__":
    unittest.main()
