"""Paperplane local companion. Runs on loopback; recordings and images stay local."""

import argparse
import atexit
import tempfile
import base64
import io
import json
import os
import queue
import threading
import time
import urllib.parse
import urllib.request
import wave
from datetime import datetime
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from zoneinfo import ZoneInfo

import psutil
import serial
import serial.tools.list_ports
from monochrome import gray_art, gray_image, monochrome_preview, pack_gray
from PIL import Image
from render import (
    ROOT,
    B,
    R,
    Y,
    art,
    canvas,
    convert_image,
    footer,
    pack,
    text,
    weather_pages,
)
from telemetry import bluetooth_reading
from settings import load_config, forecast_url

SIMULATOR = os.environ.get("PAPERPLANE_SIMULATOR") == "1"
DEMO = os.environ.get("PAPERPLANE_DEMO") == "1"
if DEMO and not SIMULATOR:
    raise ValueError("Offline demo requires the simulator; hardware is never opened")
SETTINGS = load_config(demo=DEMO)
LOCATION = SETTINGS["location"]
MODEL = os.environ.get("PAPERPLANE_MODEL", "NOTE4C")
if MODEL not in ("NOTE4", "NOTE4C"):
    raise ValueError("Unknown Paperplane model")
RUN = ROOT / "runtime" / "note4" if MODEL == "NOTE4" else ROOT / "runtime"
if SIMULATOR:
    RUN = ROOT / "runtime" / "simulator"
if DEMO:
    _demo_storage = tempfile.TemporaryDirectory(prefix="paperplane-demo-")
    atexit.register(_demo_storage.cleanup)
    RUN = ROOT.__class__(_demo_storage.name)
RUN.mkdir(exist_ok=True, parents=True)
PAGES = [
    "Today",
    "Rain outlook",
    "Focus",
    "Voice memo",
    "Wireless",
    "NFC handoff",
    "Device",
    "Print studio",
]
WEATHER_URL = forecast_url(SETTINGS)


class Device:
    def __init__(self, port, preview=False):
        self.port = port
        self.serial = None
        self.lock = threading.Lock()
        self.events = queue.Queue()
        self.state = {"connected": False}
        self.last_seen = 0
        self.error = "Device not connected"
        self.stopping = False
        if not preview:
            threading.Thread(target=self.reader, daemon=True).start()

    def reader(self):
        while not self.stopping:
            try:
                if not self.serial:
                    if not self.port:
                        candidates = [
                            p.device
                            for p in serial.tools.list_ports.comports()
                            if p.vid == 0x303A
                        ]
                        if len(candidates) != 1:
                            time.sleep(2)
                            continue
                        self.port = candidates[0]
                    s = serial.Serial()
                    s.port = self.port
                    s.baudrate = 115200
                    s.timeout = 1
                    s.write_timeout = 5
                    s.dtr = False
                    s.rts = False
                    s.open()
                    self.serial = s
                    self.error = "Waiting for Paperplane firmware"
                    self.send({"cmd": "status"})
                raw = self.serial.readline()
                if not raw:
                    continue
                try:
                    j = json.loads(raw)
                except (ValueError, UnicodeError):
                    with (RUN / "device-console.log").open("ab") as log:
                        log.write(raw)
                    continue
                if "event" not in j:
                    continue
                self.accept(j)
            except (OSError, serial.SerialException) as e:
                self.error = str(e)
                self.state["connected"] = False
                if self.serial:
                    try:
                        self.serial.close()
                    except OSError:
                        pass
                self.serial = None
                time.sleep(2)

    def accept(self, j):
        self.last_seen = time.time()
        self.state["connected"] = True
        self.error = ""
        if j["event"] == "ready":
            self.state = {
                "connected": True,
                "boot_generation": self.state.get("boot_generation", 0) + 1,
            }
        elif j["event"] == "status":
            if (
                j.get("notice") == "Focus session started"
                and j.get("focus_remaining", 0) == 0
            ):
                j["notice"] = "Focus session complete"
            self.state.update(j)
        elif j["event"] == "notice":
            self.state["notice"] = j.get("detail", "")
        elif j["event"] == "recording_wifi_paused":
            self.state["recording_wifi_paused_at"] = time.time()
        if j["event"] in (
            "recording",
            "playback",
            "playback_done",
            "chime_done",
        ):
            self.state["audio_event"] = j["event"]
            self.state["audio_event_at"] = time.time()
        if j["event"] in (
            "audio",
            "frame_stored",
            "gray_stored",
            "volume_set",
            "wifi_configured",
            "wifi_forgotten",
            "display_error",
            "error",
        ):
            self.events.put(j)

    def send(self, j):
        with self.lock:
            if not self.serial:
                raise ConnectionError(
                    f"Connect the {MODEL} over USB and install its Paperplane firmware."
                )
            if j.get("cmd") != "status" and (
                self.state.get("firmware") != "paperplane-1.0"
                or self.state.get("model", "NOTE4C") != MODEL
            ):
                raise ConnectionError(
                    f"Waiting for matching {MODEL} Paperplane firmware"
                )
            raw = (json.dumps(j, separators=(",", ":")) + "\n").encode()
            for i in range(0, len(raw), 512):
                self.serial.write(raw[i : i + 512])
                time.sleep(0.004)

    def wait(self, event, timeout=150):
        until = time.monotonic() + timeout
        while time.monotonic() < until:
            try:
                j = self.events.get(timeout=min(1, max(0.01, until - time.monotonic())))
            except queue.Empty:
                continue
            if j["event"] in ("error", "display_error"):
                raise RuntimeError(j.get("detail") or "Display refresh failed")
            if j["event"] == event:
                return j
        raise TimeoutError(
            "The device did not respond. Check USB and wait for its current refresh."
        )

    def frame(self, page, im):
        self.send(
            {"cmd": "frame", "page": page, "data": base64.b64encode(pack(im)).decode()}
        )
        self.wait("frame_stored")

    def export(self):
        samples = int(self.state.get("memo_samples", 0))
        if not samples:
            raise ValueError("Record a memo first.")
        data = bytearray()
        for offset in range(0, samples, 2048):
            self.send({"cmd": "audio", "offset": offset})
            j = self.wait("audio")
            if j["offset"] != offset:
                raise RuntimeError("Unexpected audio chunk. Retry the export.")
            data.extend(base64.b64decode(j["data"], validate=True))
        out = RUN / "memo.wav"
        with wave.open(str(out), "wb") as f:
            f.setnchannels(1)
            f.setsampwidth(2)
            f.setframerate(16000)
            f.writeframes(data)
        return out

    def grayscale(self, im):
        raw = pack_gray(im)
        for offset in (0, 30000):
            self.send(
                {
                    "cmd": "gray",
                    "offset": offset,
                    "data": base64.b64encode(raw[offset : offset + 30000]).decode(),
                }
            )
            self.wait("gray_stored")

    def snapshot(self):
        s = dict(self.state)
        s["connected"] = time.time() - self.last_seen < 180 and bool(self.serial)
        s["error"] = self.error
        return s


def fetch_weather():
    if DEMO:
        from demo_data import weather
        return weather()
    if not WEATHER_URL:
        raise ValueError("Set a location in paperplane.local.json to enable live weather")
    req = urllib.request.Request(
        WEATHER_URL, headers={"User-Agent": "paperplane-local-demo/1.0"}
    )
    with urllib.request.urlopen(req, timeout=25) as r:
        data = json.load(r)
    if not all(k in data for k in ("current", "hourly", "daily")):
        raise ValueError("Weather provider returned incomplete data")
    (RUN / "weather.json").write_text(json.dumps(data))
    return data


def desk_page():
    im, d = canvas()
    cpu = psutil.cpu_percent(interval=0.2)
    mem = psutil.virtual_memory()
    disk = psutil.disk_usage("/")
    now = datetime.now(ZoneInfo(SETTINGS["timezone"]))
    text(d, (16, 8), "A pulse on your computer.", 38)
    d.line((16, 61, 384, 61), fill=B, width=2)
    for y, label, value in (
        (80, "CPU", cpu),
        (133, "MEMORY", mem.percent),
        (186, "DISK", disk.percent),
    ):
        text(d, (18, y), label, 18)
        text(d, (316, y), f"{value:.0f}%", 22)
        d.rectangle((110, y + 9, 288, y + 24), fill=Y)
        d.rectangle(
            (110, y + 9, 110 + int(178 * value / 100), y + 24),
            fill=R if value > 80 else B,
        )
    text(
        d,
        (18, 242),
        f"FREE DISK {disk.free / 1024**3:.0f} GB   /   LIVE LOCAL MEASUREMENTS",
        13,
        regular=True,
    )
    footer(d, now.strftime("Computer snapshot · %d %b %H:%M"), 2)
    return im


class App:
    def __init__(self, port, preview=False):
        self.preview = preview
        if SIMULATOR:
            from simulator_device import SimulatedDevice

            self.device = SimulatedDevice(Device, ROOT, RUN)
        else:
            self.device = Device(port, preview)
        self.op = threading.Lock()
        self.weather = None
        self.weather_error = ""
        self.job = ""
        self.job_error = ""
        self.last_update = 0
        self.previews = {}
        for name, page in [("today", 0), ("outlook", 1), ("art", 7)]:
            path = RUN / f"{name}.png"
            if path.exists():
                self.previews[page] = path
        if MODEL == "NOTE4":
            self.save(7, gray_art())
        threading.Thread(target=self.updater, daemon=True).start()

    def save(self, page, im):
        path = RUN / f"page-{page}.png"
        (monochrome_preview(im) if MODEL == "NOTE4" and im.mode == "P" else im).save(
            path
        )
        self.previews[page] = path

    def weather_frames(self):
        pages = weather_pages(self.weather, LOCATION, "Synthetic demo" if DEMO else "Open-Meteo forecast")
        if MODEL == "NOTE4":
            # Low-probability rain bars must remain visible without yellow ink.
            pages[1].putdata([B if c == Y else c for c in pages[1].getdata()])
        return pages

    def refresh(self, push=True):
        self.weather = fetch_weather()
        self.weather_error = ""
        self.last_update = time.time()
        for p, im in enumerate(self.weather_frames()):
            self.save(p, im)
            snapshot = self.device.snapshot()
            if push and snapshot["connected"] and not snapshot.get("wifi_configured"):
                self.device.frame(p, im)

    def updater(self):
        synced = False
        generation = -1
        while True:
            try:
                with self.op:
                    snapshot = self.device.snapshot()
                    connected = (
                        snapshot["connected"]
                        and snapshot.get("firmware") == "paperplane-1.0"
                        and snapshot.get("model", "NOTE4C") == MODEL
                    )
                    if snapshot.get("boot_generation", 0) != generation:
                        synced = False
                        generation = snapshot.get("boot_generation", 0)
                    if connected and not synced:
                        self.device.send({"cmd": "time", "epoch": time.time()})
                        for p, im in (
                            enumerate(self.weather_frames())
                            if self.weather and not snapshot.get("wifi_configured")
                            else []
                        ):
                            self.device.frame(p, im)
                        synced = True
                    if not connected:
                        synced = False
                    if time.time() - self.last_update > 900:
                        self.refresh(push=connected)
            except (OSError, ValueError, RuntimeError, KeyError) as e:
                self.weather_error = str(e)
            time.sleep(20)

    def action(self, data):
        if not self.op.acquire(blocking=False):
            raise ValueError("Another update is running. Please wait.")
        self.job = data["action"]
        self.job_error = ""

        def work():
            try:
                a = data["action"]
                dev = self.device
                if DEMO and a in ("desk", "image", "export", "record", "play", "wifi", "scan", "nfc"):
                    raise ValueError("Personal data and hardware inputs are disabled in the offline demo")
                if a == "weather":
                    self.refresh()
                    if dev.snapshot().get("wifi_configured"):
                        dev.send({"cmd": "weather_refresh"})
                    dev.send({"cmd": "page", "page": 0})
                elif a == "desk":
                    im = desk_page()
                    self.save(1, im)
                    dev.frame(1, im)
                    dev.send({"cmd": "page", "page": 1})
                elif a == "art":
                    im = (
                        gray_art(7 if DEMO else int(time.time()) % 100)
                        if MODEL == "NOTE4"
                        else art(int(time.time()) % 100)
                    )
                    self.save(7, im)
                    dev.grayscale(im) if MODEL == "NOTE4" else dev.frame(7, im)
                    if MODEL != "NOTE4":
                        dev.send({"cmd": "page", "page": 7})
                elif a == "image":
                    raw = base64.b64decode(data["data"], validate=True)
                    with Image.open(io.BytesIO(raw)) as source:
                        im = (
                            gray_image(source)
                            if MODEL == "NOTE4"
                            else convert_image(source)
                        )
                    self.save(7, im)
                    dev.grayscale(im) if MODEL == "NOTE4" else dev.frame(7, im)
                    if MODEL != "NOTE4":
                        dev.send({"cmd": "page", "page": 7})
                elif a == "export":
                    dev.export()
                elif a == "page":
                    if (
                        MODEL == "NOTE4"
                        and int(data["page"]) == 7
                        and 7 in self.previews
                    ):
                        with Image.open(self.previews[7]) as im:
                            dev.grayscale(im)
                    else:
                        dev.send({"cmd": "page", "page": int(data["page"])})
                elif a == "sim_control" and SIMULATOR:
                    dev.control(data)
                elif a == "sim_button" and SIMULATOR:
                    dev.button(data["button"])
                elif a == "volume":
                    level = data.get("level")
                    if type(level) is not int or not 0 <= level <= 100:
                        raise ValueError("Volume must be an integer from 0 to 100")
                    dev.send({"cmd": "volume", "level": level})
                    dev.wait("volume_set")
                elif a == "wifi":
                    if "wifi_configured" not in dev.snapshot() or SIMULATOR:
                        raise ValueError(
                            "Wi-Fi setup requires the updated device firmware"
                        )
                    ssid, password = data.get("ssid"), data.get("password", "")
                    if not isinstance(ssid, str) or not 1 <= len(ssid.encode()) <= 32:
                        raise ValueError("Network name must be 1–32 UTF-8 bytes")
                    if (
                        not isinstance(password, str)
                        or not (
                            len(password.encode()) == 0
                            or 8 <= len(password.encode()) <= 63
                        )
                        or "\x00" in ssid
                        or "\x00" in password
                    ):
                        raise ValueError("Password must be empty or 8–63 UTF-8 bytes")
                    dev.send({"cmd": "wifi", "ssid": ssid, "password": password})
                    dev.wait("wifi_configured")
                elif a == "wifi_forget":
                    if "wifi_configured" not in dev.snapshot() or SIMULATOR:
                        raise ValueError(
                            "Wi-Fi setup requires the updated device firmware"
                        )
                    dev.send({"cmd": a})
                    dev.wait("wifi_forgotten")
                elif a == "weather_refresh":
                    dev.send({"cmd": a})
                elif a == "mute":
                    dev.send(
                        {"cmd": "mute", "enabled": bool(data.get("enabled", True))}
                    )
                elif a == "focus":
                    dev.send({"cmd": "focus", "minutes": int(data.get("minutes", 25))})
                elif a in (
                    "record",
                    "play",
                    "chime",
                    "scan",
                    "nfc",
                    "nfc_restore",
                    "sleep",
                ):
                    dev.send({"cmd": a})
                else:
                    raise ValueError("Unknown action")
            except (OSError, ValueError, RuntimeError, KeyError) as e:
                self.job_error = str(e)
            finally:
                self.job = ""
                self.op.release()

        threading.Thread(target=work, daemon=True).start()

    def state(self):
        return {
            "simulation": SIMULATOR,
            "demo": DEMO,
            "location": LOCATION,
            "model": MODEL,
            "preview": self.preview,
            "device": self.device.snapshot(),
            "bluetooth": bluetooth_reading(RUN / "battery-monitor.jsonl")
            if MODEL == "NOTE4" and not SIMULATOR
            else None,
            "weather": self.weather,
            "weather_error": self.weather_error,
            "job": self.job,
            "job_error": self.job_error,
            "memo": (RUN / "memo.wav").exists(),
            "previews": list(self.previews),
            "updated": self.last_update,
        }


class Handler(BaseHTTPRequestHandler):
    def log_message(self, *args):
        pass

    def respond(self, code, data, kind="application/json"):
        body = json.dumps(data).encode() if kind == "application/json" else data
        self.send_response(code)
        self.send_header("Content-Type", kind)
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.send_header("X-Content-Type-Options", "nosniff")
        self.end_headers()
        self.wfile.write(body)

    def local_host(self):
        return self.headers.get("Host") in {
            f"127.0.0.1:{self.server.server_port}",
            f"localhost:{self.server.server_port}",
        }

    def do_GET(self):
        if not self.local_host():
            return self.respond(403, {"error": "Local host required"})
        path = urllib.parse.urlparse(self.path).path
        if path == "/api/status":
            return self.respond(200, APP.state())
        if path.startswith("/preview/"):
            try:
                p = int(path.split("/")[-1])
                f = APP.previews[p]
                return self.respond(200, f.read_bytes(), "image/png")
            except (ValueError, KeyError, FileNotFoundError):
                return self.respond(404, {"error": "Preview not available yet"})
        if path == "/memo.wav" and (RUN / "memo.wav").exists():
            return self.respond(200, (RUN / "memo.wav").read_bytes(), "audio/wav")
        if path == "/simulator.png" and SIMULATOR:
            image = RUN / "display.png"
            if image.exists():
                return self.respond(200, image.read_bytes(), "image/png")
            return self.respond(404, {"error": "Simulator display not ready"})
        files = {
            "/": ("companion/static/index.html", "text/html; charset=utf-8"),
            "/style.css": ("companion/static/style.css", "text/css"),
            "/app.js": ("companion/static/app.js", "application/javascript"),
            "/font.ttf": ("assets/BarlowCondensed-SemiBold.ttf", "font/ttf"),
            "/body.ttf": ("assets/Barlow-Regular.ttf", "font/ttf"),
        }
        if path in files:
            file, kind = files[path]
            return self.respond(200, (ROOT / file).read_bytes(), kind)
        self.respond(404, {"error": "Not found"})

    def do_POST(self):
        if not self.local_host():
            return self.respond(403, {"error": "Local host required"})
        # Loopback + exact Origin check prevents a remote website driving local hardware.
        origin = self.headers.get("Origin")
        expected = f"http://{self.headers.get('Host')}"
        if origin and origin != expected:
            return self.respond(403, {"error": "Cross-origin request refused"})
        if self.path != "/api/action":
            return self.respond(404, {"error": "Not found"})
        try:
            n = int(self.headers.get("Content-Length", "0"))
            if not 0 < n <= 12_000_000:
                raise ValueError("Upload must be smaller than 9 MB")
            data = json.loads(self.rfile.read(n))
            APP.action(data)
            self.respond(202, {"ok": True})
        except (ValueError, KeyError, ConnectionError) as e:
            self.respond(400, {"error": str(e)})


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--port")
    parser.add_argument("--http", type=int, default=8742)
    parser.add_argument("--preview", action="store_true")
    args = parser.parse_args()
    APP = App(args.port, args.preview)
    print(f"Paperplane: http://127.0.0.1:{args.http}", flush=True)
    ThreadingHTTPServer(("127.0.0.1", args.http), Handler).serve_forever()
