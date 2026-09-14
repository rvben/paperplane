# Configuration and privacy

## Offline first

`./demo` always uses synthetic weather and fresh temporary simulator storage.
It ignores local deployment configuration. The ordinary simulator studio
(`./run-simulator.sh`) uses isolated persistent storage and can fetch live
weather when configured.

Copy `config.example.json` to `paperplane.local.json` and edit these fields:

| Field | Meaning |
| --- | --- |
| `location` | A 1–24 character ASCII label for the screen |
| `latitude`, `longitude` | Set both to numbers; leave both `null` to disable weather |
| `timezone` | An IANA timezone name, such as `UTC` |
| `nfc_url` | An ASCII HTTPS URL up to 200 characters, without embedded credentials |

Restart the companion after changing this file. For autonomous device weather
or a new NFC destination, rebuild and reinstall the firmware: the build turns
these settings into an ignored generated header. A custom config path can be
supplied through `PAPERPLANE_CONFIG`.

Live weather requests send the configured coordinates to Open-Meteo. The
companion fetches every fifteen minutes while running. The hardware firmware
can fetch independently after Wi-Fi setup. With no coordinates configured,
neither requests live weather. A saved forecast may remain visible offline.
Weather is forecast data, not an outdoor sensor measurement.

## Local hardware studio

```sh
./setup.sh
./run-note4.sh --port YOUR_SERIAL_PORT
# Or, for NOTE4C:
./run.sh --port YOUR_SERIAL_PORT
```

The studio binds to loopback. NOTE4 uses port 8743; NOTE4C uses 8742. Enter a
2.4 GHz Wi-Fi connection through **Wireless** on updated hardware firmware.
The password is sent locally over USB and saved by the device; it is not a
repository setting. Nearby Bluetooth page control is a demonstration interface,
not authenticated access control.

Photos are converted locally. Microphone recordings remain local and are never
sent to a transcription service. Exporting a WAV creates a local file. NFC
changes the device's tag; it is not a general-purpose NFC reader. The firmware
backs up the original tag data before writing a new link and supports restore.

## Before sharing

Use the explicitly labelled offline demo for screenshots. Exclude browser chrome,
local paths, device IDs, network names, recordings and personal photographs.
Do not commit local configuration, generated firmware settings, runtime caches,
flash backups or built firmware images. Flash backups can contain credentials.

`python3 tools/check_public_tree.py` checks repository files for forbidden
artifacts and common accidental disclosure patterns. It complements review;
it cannot determine whether arbitrary text or photographs are personal.
