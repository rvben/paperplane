# Paperplane

**A little more present.** An e-paper desk companion for Zectrix NOTE4 and
NOTE4C—with weather, a focus timer, voice memos and a small print studio.

![Paperplane's browser studio showing a synthetic forecast on the NOTE4 firmware framebuffer, with front and side controls.](docs/images/paperplane.jpg)

*Actual Paperplane firmware running in Esprite. The screenshot uses synthetic
weather; it contains no personal location or device data.*

## Try it without hardware

```sh
./demo
```

Open [**localhost:8745**](http://127.0.0.1:8745). The first run creates a Python environment,
installs pinned dependencies, downloads a pinned Esprite revision and builds
the simulator. Later runs reuse that build.

Requires **Python 3.10+**, **CMake 3.20+**, **Git** and a **C++17 compiler** on
macOS or Linux. No ESP-IDF installation, USB device, account or API key is
needed for the simulator. On macOS, install the command line developer tools;
on Linux, install your distribution's compiler, CMake and Python venv packages.

Try these three things:

1. Press the side **DOWN** button to reach the rain outlook.
2. Select **Focus**, start a one-minute session, then **Advance virtual time**.
3. Open **Print studio** and make a landscape in sixteen shades of gray.

The offline demo uses fixed synthetic weather, procedural artwork and fresh
temporary storage. It does not fetch live weather, scan a network, open USB,
read a personal recording or accept photo uploads. Its screen is the actual
firmware framebuffer, not an HTML drawing of the device UI.

## Two kinds of ink

| | NOTE4 | NOTE4C |
| --- | --- | --- |
| Display | 400 × 300, black/white and 16 gray levels | 400 × 300, black/white/red/yellow |
| Everyday pages | Changed-region partial refresh | Full refresh |
| Interaction | Responsive page controls and focus countdown | Deliberate page changes; allow roughly 15–25 seconds |
| Artwork | Grayscale landscape or local photograph | Four-pigment generative print or local photograph |
| Esprite reference build | Included | Hardware build only |

Both boards use an ESP32-S3 with audio, Wi-Fi, Bluetooth LE, NFC and RTC
peripherals. Their display drivers are different: **never flash a NOTE4 image
onto a NOTE4C, or vice versa**. Neither device is treated as a touchscreen.

## Eight pages, one small companion

| Page | Purpose |
| --- | --- |
| Today | Current conditions, temperature, wind and daily outlook |
| Rain outlook | Eight-hour precipitation probabilities |
| Focus | A timer that runs on the device while it remains awake |
| Voice memo | Eight seconds of local recording, playback and WAV export |
| Wireless | Wi-Fi setup/scan and Bluetooth page control |
| NFC handoff | A configurable HTTPS link, with original-tag backup and restore |
| Device | Battery, memory, RTC and hardware status |
| Print studio | Procedural artwork and locally converted photographs |

The physical side buttons turn pages. The front **OK** button runs the current
page's action. Hold **DOWN/power** to sleep; use the power button to wake.
The retained e-paper image requires no continuous refresh.

## Same application, different hardware boundary

Paperplane's C++ application, canvas renderer, NOTE4 panel orchestration,
forecast parser and memo journal are shared between the hardware and simulator
builds. [Esprite](https://github.com/rvben/esprite) supplies the host runtime and
peripheral shims. Paperplane keeps its own HTML studio and communicates with
the runner through its persistent JSON protocol.

The simulator exercises navigation, rendering, timer completion, settings,
frame transfer and sleep/wake state. Audio, microphone, NFC, real radio and
power consumption are **not emulated**. Injected battery and memory figures
are not physical measurements. Panel timings are model inputs, not promises
about browser or hardware wall-clock behavior.

Read the [architecture and testing guide](docs/development.md).

## Bring your own location and hardware

Live weather is disabled by default. Copy the configuration template to an
ignored local file, then set your location and optional NFC destination:

```sh
cp config.example.json paperplane.local.json
```

Coordinates, location labels and generated deployment settings stay out of Git.
The offline demo ignores this file entirely. Never put a Wi-Fi password in it;
configure Wi-Fi through the local hardware studio.

- [Configuration and privacy](docs/configuration.md)
- [Build, back up and install on hardware](docs/hardware.md)
- [Hardware validation and known limits](docs/validation.md)

## Test it

```sh
./test.sh
```

Tests run against the real C++ simulator and Python bridge. They cover page
buttons, actual framebuffer pixels, focus completion, malformed-frame
recovery, persistent settings, sleep/wake, invalid forecasts, interrupted memo
writes and offline-demo isolation. The simulator does not need a physical
board to pass. CI runs the same command on macOS and Linux.

## License and attribution

Paperplane application code is **MIT licensed**. Vendored Zectrix drivers and
cJSON retain their MIT notices. Barlow fonts retain the **SIL Open Font License**.
Build-time dependencies retain their own licenses.
See [LICENSE](LICENSE) and [third-party notices](THIRD_PARTY_NOTICES.md).

This is an independent reference application, not an official Zectrix firmware
release or an implementation of the manufacturer's AI service.
