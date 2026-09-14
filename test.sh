#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
./build-simulator.sh
.venv/bin/python -m unittest discover -s tests -v
