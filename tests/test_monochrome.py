import sys
import unittest
from pathlib import Path

from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "companion"))
from monochrome import gray_art, gray_image, monochrome_preview, pack_gray


class MonochromeTests(unittest.TestCase):
    def test_native_gray_nibbles(self):
        im = Image.new("L", (400, 300))
        im.putdata([i % 16 * 17 for i in range(120000)])
        raw = pack_gray(im)
        self.assertEqual(len(raw), 60000)
        self.assertEqual(raw[:8], bytes.fromhex("01 23 45 67 89 ab cd ef"))

    def test_color_semantics_preserve_ink_and_paper(self):
        im = Image.new("P", (4, 1))
        im.putdata([0, 1, 2, 3])
        self.assertEqual(list(monochrome_preview(im).getdata()), [0, 255, 255, 0])

    def test_photo_crop_and_native_shades(self):
        im = gray_image(Image.linear_gradient("L").resize((120, 700)))
        self.assertEqual(im.size, (400, 300))
        self.assertTrue(all(x % 17 == 0 for x in im.getdata()))
        self.assertEqual(set(gray_art().getdata()), set(range(0, 256, 17)))

    def test_reject_wrong_dimensions(self):
        with self.assertRaises(ValueError):
            pack_gray(Image.new("L", (300, 400)))


class DeviceRoutingTests(unittest.TestCase):
    def test_wrong_model_cannot_receive_mutating_commands(self):
        from unittest.mock import Mock, patch

        import server

        dev = server.Device(None, preview=True)
        dev.serial = Mock()
        dev.state = {"firmware": "paperplane-1.0", "model": "NOTE4C"}
        with patch.object(server, "MODEL", "NOTE4"), self.assertRaises(ConnectionError):
            dev.send({"cmd": "sleep"})
        dev.serial.write.assert_not_called()
