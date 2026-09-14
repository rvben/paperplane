#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
export PAPERPLANE_DEMO=1 PAPERPLANE_MODEL=NOTE4 PAPERPLANE_SIMULATOR=1
exec .venv/bin/python companion/server.py --http 8745 "$@"
