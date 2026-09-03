#!/usr/bin/env bash
# Build the deployable static site: compile the meditation generator and emit
# index.html into dist/. Aviation law: exit non-zero on any failure, no silent
# passes. The C++ compiler is the gate — if the kernel doesn't build, no deploy.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"

echo "=== muse build ==="
mkdir -p dist build

# Compile the generator. -O2 for a lean binary (the deliverable is the HTML,
# but a tight generator mirrors the ≤30MB discipline on the wasm side).
g++ -std=c++17 -O2 \
    -I src/kernel/include -I src/emit/include \
    apps/meditation/meditation.cpp \
    -o build/muse_meditation

# Emit the standalone page into dist/.
MUSE_OUT=dist/index.html ./build/muse_meditation

# Size gate: the whole site must be provably small. 30MB ceiling is for the
# wasm deliverable; a static site is measured in KB. Fail loudly if something
# regresses past 1MB.
SIZE=$(wc -c < dist/index.html)
echo "dist/index.html: ${SIZE} bytes"
if [ "$SIZE" -gt 1048576 ]; then
  echo "FAIL: dist/index.html exceeds 1MB ($SIZE bytes)" >&2
  exit 1
fi

echo "=== build complete ==="
ls -la dist/
