"""Exercise real pyserial over a PTY with a protocol-level device simulator."""

import base64
import json
import os
import pty
import select
import sys
import threading
import time
import unittest
import wave
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "companion"))
from render import art, pack
from server import RUN, Device


class UsbProtocolTests(unittest.TestCase):
    def test_frame_transfer_and_chunked_audio_export(self):
        master, slave = pty.openpty()
        name = os.ttyname(slave)
        received = []
        stop = threading.Event()
        audio = bytes(range(256)) * 32

        def reply(j):
            os.write(master, (json.dumps(j) + "\n").encode())

        def firmware():
            buffer = b""
            while not stop.is_set():
                try:
                    if not select.select([master], [], [], 0.2)[0]:
                        continue
                    buffer += os.read(master, 8192)
                except OSError:
                    break
                while b"\n" in buffer:
                    raw, buffer = buffer.split(b"\n", 1)
                    try:
                        j = json.loads(raw)
                    except ValueError:
                        continue
                    if j.get("cmd") == "status":
                        reply(
                            {
                                "event": "status",
                                "firmware": "paperplane-1.0",
                                "memo_samples": len(audio) // 2,
                            }
                        )
                    if j.get("cmd") == "frame":
                        received.append(base64.b64decode(j["data"]))
                        reply({"event": "frame_stored"})
                    if j.get("cmd") == "audio":
                        offset = j["offset"]
                        reply(
                            {
                                "event": "audio",
                                "offset": offset,
                                "total": len(audio) // 2,
                                "data": base64.b64encode(
                                    audio[offset * 2 : (offset + 2048) * 2]
                                ).decode(),
                            }
                        )

        thread = threading.Thread(target=firmware, daemon=True)
        thread.start()
        dev = Device(name)
        prior = (RUN / "memo.wav").read_bytes() if (RUN / "memo.wav").exists() else None
        try:
            deadline = time.time() + 5
            while not dev.snapshot()["connected"] and time.time() < deadline:
                time.sleep(0.05)
            self.assertTrue(dev.snapshot()["connected"])
            im = art(4)
            dev.frame(7, im)
            self.assertEqual(received, [pack(im)])
            path = dev.export()
            with wave.open(str(path)) as f:
                self.assertEqual(f.getframerate(), 16000)
                self.assertEqual(f.getnchannels(), 1)
                self.assertEqual(f.readframes(99999), audio)
        finally:
            dev.stopping = True
            stop.set()
            if dev.serial:
                dev.serial.close()
            thread.join(timeout=1)
            os.close(master)
            os.close(slave)
            if prior is None:
                (RUN / "memo.wav").unlink(missing_ok=True)
            else:
                (RUN / "memo.wav").write_bytes(prior)


if __name__ == "__main__":
    unittest.main()
