# Hardware build and installation

The simulator is the quickest way to try Paperplane. Flashing is optional and
replaces the firmware on a physical device. Keep a separate original backup
for each board, and identify the model before building.

## Build

Install Espressif ESP-IDF **5.4.3** with ESP32-S3 tools. Set `IDF_PATH` to that
installation and, if needed, `IDF_TOOLS_PATH` to its tools directory.

```sh
./build-firmware.sh note4
# Or:
./build-firmware.sh note4c
```

The scripts create separate `firmware/build-note4` and `firmware/build-note4c`
directories. They generate neutral starter artwork and load optional settings
from `paperplane.local.json`. ESP-IDF downloads the pinned audio codec dependency
(1.5.11) through its component manager. No proprietary firmware image is included.

## Back up before installing

Activate the ESP-IDF environment. Replace the example port with the port of the
intended device. On macOS it is usually a `/dev/cu.*` port; on Linux it is often
`/dev/ttyACM0`. Disconnect unrelated boards if identification is uncertain.

```sh
export PORT=/dev/ttyACM0
mkdir -p backups/note4
esptool.py --chip esp32s3 --port "$PORT" --baud 115200 \
  read_flash 0 0x1000000 backups/note4/original.bin
```

Confirm the backup is exactly **16,777,216 bytes**, calculate a SHA-256 checksum
and keep it privately. Use a separate directory for NOTE4C. The NFC tag is
separate hardware and is not included in an ESP flash backup.

## Install the matching build

Stop any companion using the serial port, then flash the build you just made:

```sh
(cd firmware && idf.py -B build-note4 -p "$PORT" flash)
```

For NOTE4C, use `build-note4c`. Never cross-flash the display variants. Use the
matching studio after installation. If USB does not recover after flashing,
reconnect the intended board's USB cable and check the port again.

Restore a board using its own complete backup:

```sh
esptool.py --chip esp32s3 --port "$PORT" --baud 115200 \
  write_flash 0 backups/note4/original.bin
```

No erase-all command is required by this guide. Stored credentials and personal
recordings are part of the device's private state, not project assets.

## Refresh expectations

NOTE4 uses partial black/white updates and full refreshes for grayscale. Returning
from grayscale resets the monochrome baseline. NOTE4C uses slower full refreshes;
allow roughly 15–25 seconds and do not design interactions around animation.
Temperature and hardware batches can change the observed duration.
