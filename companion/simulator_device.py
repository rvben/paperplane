"""Esprite daemon transport; no USB or physical device is opened."""

import atexit
import json
import os
import subprocess
import threading
import time


def SimulatedDevice(base, root, run):
    class Transport(base):
        def __init__(self):
            super().__init__(None, preview=True)
            self.rpc_lock = threading.RLock()
            self.cursor = 0
            env = dict(os.environ, ESPRITE_STATE_DIR=str(run / "nvs"))
            self.process = subprocess.Popen(
                [str(root / "simulator/build/paperplane-sim"), "run"],
                stdin=subprocess.PIPE,
                stdout=subprocess.PIPE,
                text=True,
                stderr=(run / "esprite.log").open("a"),
                env=env,
            )
            atexit.register(self.close)
            self.rpc({"cmd": "boot", "target": "note4"})
            self.collect()
            threading.Thread(target=self.pump, daemon=True).start()

        def snapshot(self):
            state = dict(self.state)
            state["connected"] = self.process.poll() is None and not self.error
            state["error"] = self.error
            return state

        def close(self):
            self.stopping = True
            self.process.terminate()
            try:
                self.process.wait(timeout=3)
            except subprocess.TimeoutExpired:
                self.process.kill()
                self.process.wait()

        def rpc(self, data):
            with self.rpc_lock:
                self.process.stdin.write(json.dumps(data) + "\n")
                self.process.stdin.flush()
                line = self.process.stdout.readline()
                if not line:
                    raise ConnectionError(
                        "Esprite stopped; restart the simulator studio"
                    )
                result = json.loads(line)
                if "error" in result:
                    raise RuntimeError(str(result["error"]))
                return result

        def collect(self):
            text = self.rpc({"cmd": "logs"})["serial"]
            for line in text[self.cursor :].splitlines():
                try:
                    event = json.loads(line)
                except ValueError:
                    continue
                if "event" in event:
                    self.accept(event)
            self.cursor = len(text)

        def send(self, data):
            with self.rpc_lock:
                self.rpc({"cmd": "serial", "sub": "send", "text": json.dumps(data)})
                self.collect()

        def button(self, name):
            if name not in ("UP", "DOWN", "OK"):
                raise ValueError("Unknown simulator button")
            with self.rpc_lock:
                self.rpc({"cmd": "button", "which": name})
                self.collect()

        def control(self, data):
            with self.rpc_lock:
                if data.get("control") == "advance":
                    self.rpc({"cmd": "steps", "n": 1200})
                elif data.get("control") == "battery":
                    pct = data.get("percent")
                    if type(pct) is not int or not 0 <= pct <= 100:
                        raise ValueError("Battery must be 0 to 100")
                    self.rpc(
                        {"cmd": "battery", "pct": pct, "charging": False, "vbus": False}
                    )
                elif data.get("control") == "hold_down":
                    self.rpc({"cmd": "gpio", "pin": 18, "level": 0})
                    self.rpc({"cmd": "steps", "n": 70})
                    self.rpc({"cmd": "gpio", "pin": 18, "level": 1})
                else:
                    raise ValueError("Unknown simulation control")
                self.send({"cmd": "status"})

        def pump(self):
            while not self.stopping:
                try:
                    with self.rpc_lock:
                        self.rpc({"cmd": "steps", "n": 1})
                        self.collect()
                        tmp = run / "display-next.png"
                        self.rpc({"cmd": "screenshot", "out": str(tmp)})
                        tmp.replace(run / "display.png")
                    time.sleep(0.1)
                except (OSError, ValueError, RuntimeError) as exc:
                    self.state["connected"] = False
                    self.error = str(exc)
                    return

    return Transport()
