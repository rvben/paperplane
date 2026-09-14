"""Integration checks against actual firmware compiled into Esprite."""

import base64
import json
import os
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BINARY = ROOT / "simulator/build/paperplane-sim"


@unittest.skipUnless(BINARY.exists(), "Build the Esprite simulator first")
class SimulatorTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.start()

    def start(self):
        self.p = subprocess.Popen(
            [str(BINARY), "run"],
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            stderr=subprocess.DEVNULL,
            text=True,
            env=dict(os.environ, ESPRITE_STATE_DIR=self.tmp.name),
        )
        self.rpc(cmd="boot", target="note4")

    def stop(self):
        self.p.stdin.close()
        self.p.wait(timeout=5)
        self.p.stdout.close()

    def tearDown(self):
        self.stop()
        self.tmp.cleanup()

    def rpc(self, **data):
        self.p.stdin.write(json.dumps(data) + "\n")
        self.p.stdin.flush()
        line = self.p.stdout.readline()
        self.assertTrue(line, "Simulator stopped unexpectedly")
        result = json.loads(line)
        self.assertNotIn("error", result)
        return result

    def send(self, **data):
        self.rpc(cmd="serial", sub="send", text=json.dumps(data))

    def events(self):
        return [
            json.loads(s)
            for s in self.rpc(cmd="logs")["serial"].splitlines()
            if s.startswith("{")
        ]

    def status(self):
        self.send(cmd="status")
        return [e for e in self.events() if e["event"] == "status"][-1]

    def test_real_button_navigation_and_panel(self):
        self.rpc(cmd="button", which="DOWN")
        self.assertEqual(self.status()["page"], 1)
        self.rpc(cmd="button", which="UP")
        self.assertEqual(self.status()["page"], 0)
        result = self.rpc(cmd="screenshot", out=self.tmp.name + "/frame.png")
        self.assertEqual((result["w"], result["h"]), (400, 300))
        self.assertGreater(Path(self.tmp.name + "/frame.png").stat().st_size, 1000)

    def test_complete_frame_transport(self):
        raw = bytes([0]) * 30000
        self.send(cmd="frame", page=0, data=base64.b64encode(raw).decode())
        self.assertTrue(any(e["event"] == "frame_stored" for e in self.events()))

    def test_invalid_frame_keeps_last_complete_display(self):
        from PIL import Image

        self.send(cmd="frame", page=0, data=base64.b64encode(bytes(30000)).decode())
        before = self.tmp.name + "/before.png"
        after = self.tmp.name + "/after.png"
        self.rpc(cmd="screenshot", out=before)
        self.send(cmd="frame", page=0, data="broken-payload")
        self.rpc(cmd="screenshot", out=after)
        self.assertTrue(any(e["event"] == "error" for e in self.events()))
        with Image.open(before) as a, Image.open(after) as b:
            self.assertEqual(a.tobytes(), b.tobytes())
            self.assertEqual(a.convert("RGB").getpixel((200, 150)), (0, 0, 0))

    def test_timer_finishes_in_virtual_time(self):
        self.send(cmd="focus", minutes=1)
        self.assertGreater(self.status()["focus_remaining"], 0)
        self.rpc(cmd="steps", n=1500)
        self.assertEqual(self.status()["focus_remaining"], 0)
        self.assertTrue(any(e["event"] == "focus_done" for e in self.events()))

    def test_completed_timer_pixels_do_not_reset_to_duration(self):
        from PIL import Image

        self.send(cmd="focus", minutes=1)
        self.send(cmd="focus", minutes=1)  # cancel: idle duration is 01:00
        idle = self.tmp.name + "/idle.png"
        done = self.tmp.name + "/done.png"
        self.rpc(cmd="screenshot", out=idle)
        self.send(cmd="focus", minutes=1)
        self.rpc(cmd="steps", n=1500)
        self.rpc(cmd="screenshot", out=done)
        with Image.open(idle) as a, Image.open(done) as b:
            self.assertNotEqual(
                a.crop((75, 80, 330, 165)).tobytes(),
                b.crop((75, 80, 330, 165)).tobytes(),
            )

    def test_persistent_volume_and_invalid_input(self):
        self.send(cmd="volume", level=95)
        self.assertEqual(self.status()["output_volume"], 95)
        self.send(cmd="volume", level=101)
        self.assertEqual(self.status()["output_volume"], 95)
        self.stop()
        self.start()
        self.assertEqual(self.status()["output_volume"], 95)

    def test_injected_battery_and_unsupported_audio(self):
        self.rpc(cmd="battery", pct=20, charging=False, vbus=False)
        self.assertEqual(self.status()["battery_percent_estimate"], 20)
        self.send(cmd="mute", enabled=False)
        self.send(cmd="record")
        self.assertEqual(self.status()["memo_samples"], 0)
        self.assertEqual(self.status()["notice"], "Audio codec unavailable")

    def test_sleep_and_button_wake(self):
        self.send(cmd="volume", level=100)
        self.send(cmd="sleep")
        self.rpc(cmd="steps", n=2)
        self.rpc(cmd="button", which="DOWN")
        self.assertEqual(self.status()["output_volume"], 100)
        self.assertGreaterEqual(sum(e["event"] == "ready" for e in self.events()), 2)
