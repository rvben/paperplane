# Development and test boundaries

Paperplane is independently versioned in `VERSION`. The simulator pins Esprite
to a reviewed commit in `simulator/CMakeLists.txt`; it does not track a moving
branch. cJSON 1.7.19 is vendored for the host build, so a simulator user does not
need ESP-IDF sources. The hardware build uses ESP-IDF's cJSON component.

| Directory | Responsibility |
| --- | --- |
| `firmware/main` | Shared application, canvas, forecast parser and memo journal |
| `firmware/components` | Vendored board and panel drivers with upstream notices |
| `simulator` | Host platform adapter, file-backed memo storage and Esprite runner |
| `companion` | Local HTTP studio, USB/simulator transport and image conversion |
| `tools` | Asset/config generation, public-tree check and optional BLE monitor |
| `tests` | Pixel/protocol, storage, configuration and lifecycle regressions |

## Iterate

```sh
./build-simulator.sh
./run-demo.sh
.venv/bin/python -m unittest discover -s tests -v
```

To work on Esprite alongside Paperplane, explicitly opt into a local checkout:

```sh
./build-simulator.sh -DESPRITE_SOURCE_DIR=/path/to/esprite
```

The default build fetches the public pinned revision. Native setup/loop execution
and framebuffer capture happen inside the runner. The browser does not duplicate
page drawing or focus timer logic. The companion serializes JSON transactions
and atomically replaces captured PNG files.

Temporary demo state is removed when the studio exits. Ordinary simulated state
lives under `runtime/simulator`; physical-device runtime directories are separate.

## What the tests prove

The Python suite drives the actual runner to check buttons, timer completion,
frame transfer, invalid-payload retention, persisted volume and sleep/wake.
`paperplane-feature-checks` exercises the real memo journal against simulated
flash writes: an interrupted or corrupt new recording retains the previous
complete recording. It also tests forecast parsing and both forecast renderers.
The PTY protocol test runs the USB transport against a synthetic serial peer.

Audio recording, RF behavior, e-paper electronics and battery endurance still
require hardware tests. A passing synthetic PCM storage test does not validate
a microphone. Modelled refresh durations do not measure physical timing.

## Optional Bluetooth monitor

Install `bleak` separately, then run:

```sh
.venv/bin/python tools/note4_monitor.py --address YOUR_DEVICE_ADDRESS
```

This reads battery/uptime telemetry without USB. Addresses and logs belong in
local runtime data. Studio control commands still use USB.
