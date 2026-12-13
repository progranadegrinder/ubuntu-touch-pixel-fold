#!/bin/bash
# Build repowerd for arm64 (Ubuntu Touch 24.04-2.x), with the same options as the
# UBports package (hybris + LSC + binder), tests off.
# Usage: ./build-repowerd.sh [path-to-repowerd-source]   (default: ~/dev/ubports-refs/repowerd)
set -euo pipefail
SRC="$(realpath "${1:-$HOME/dev/ubports-refs/repowerd}")"
HERE="$(cd "$(dirname "$0")" && pwd)"
# Drop test-only build-deps (<!nocheck>): tests are not built here.
grep -v '<!nocheck>' "$SRC/debian/control" > "$HERE/control"
docker build --platform linux/arm64 -t repowerd-build-arm64 "$HERE"
docker run --rm --platform linux/arm64 -u "$(id -u):$(id -g)" -v "$SRC":/src repowerd-build-arm64 bash -c '
  set -e
  cmake -S /src -B /src/build-felix -DCMAKE_BUILD_TYPE=RelWithDebInfo -DCMAKE_INSTALL_PREFIX=/usr \
        -DREPOWERD_BUILD_TESTS=OFF -DENABLE_WERROR=OFF \
        -DREPOWERD_ENABLE_HYBRIS=ON -DREPOWERD_ENABLE_LSC=ON -DREPOWERD_ENABLE_BINDER=ON
  cmake --build /src/build-felix -j"$(nproc)"
  DESTDIR=/src/build-felix/install cmake --install /src/build-felix
  BIN=$(find /src/build-felix/install -type f -name repowerd -perm -u+x | head -1)
  strip -o /src/build-felix/repowerd "$BIN"
'
echo "Stripped daemon: $SRC/build-felix/repowerd"
