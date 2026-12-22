#!/bin/bash
#
# Builds receivemidispy, or its unit tests, on macOS with the Command Line
# Tools only (no Xcode), for local use, through the CMakeLists.txt at the root
# of the repository. CLion can open that same CMakeLists.txt.
#
# usage: Scripts/build-macos-clt.sh [main|tests]   (default: main)
#
# main  -> Builds/MacOSX/build/clt/receivemidispy
# tests -> Builds/MacOSX/build/clt/ReceiveMIDITests (also runs them)

set -euo pipefail

TARGET=${1:-main}
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT="$ROOT/Builds/MacOSX/build/clt"

case "$TARGET" in
    main)  BIN=receivemidispy ;;
    tests) BIN=ReceiveMIDITests ;;
    *)
        echo "usage: $0 [main|tests]" >&2
        exit 2
        ;;
esac

cmake -S "$ROOT" -B "$OUT" -DCMAKE_BUILD_TYPE=Release > /dev/null
cmake --build "$OUT" --target "$BIN" -j "$(sysctl -n hw.ncpu)"
echo "Built $OUT/$BIN"

if [ "$TARGET" = tests ]; then
    "$OUT/$BIN"
fi
