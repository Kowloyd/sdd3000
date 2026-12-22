#!/usr/bin/env bash
# Usage: scripts/build.sh [preset] [extra cmake options]
# Example: scripts/build.sh mac -DRACKDELAY_INSTALL_PLUGIN=ON
set -euo pipefail
cd "$(dirname "$0")/.."

if [[ "$(uname)" == "Darwin" ]]; then default=mac; else default=linux; fi
preset="${1:-$default}"
if [[ $# -gt 0 ]]; then shift; fi

cmake --preset "$preset" "$@"
cmake --build --preset "$preset" --parallel
ctest --preset "$preset"
