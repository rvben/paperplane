#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
./setup.sh
.venv/bin/python tools/prepare_assets.py --output simulator/build/generated
if [[ ! -f simulator/build/CMakeCache.txt || $# -gt 0 ]]; then
  cmake -S simulator -B simulator/build -DCMAKE_BUILD_TYPE=Release "$@"
fi
cmake --build simulator/build --target paperplane-sim paperplane-feature-checks --parallel "${CMAKE_BUILD_PARALLEL_LEVEL:-4}"
