#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
model="${1:-}"
case "$model" in
  note4) mono=ON ;;
  note4c) mono=OFF ;;
  *) echo 'Usage: ./build-firmware.sh note4|note4c' >&2; exit 2 ;;
esac
: "${IDF_PATH:?Set IDF_PATH to an ESP-IDF 5.4.3 installation}"
./setup.sh
.venv/bin/python tools/prepare_assets.py --hardware --output firmware/generated
source "$IDF_PATH/export.sh" >/dev/null
cd firmware
idf.py -B "build-$model" -D "SDKCONFIG=sdkconfig.$model" \
  -D IDF_TARGET=esp32s3 -D "PAPERPLANE_NOTE4=$mono" build
