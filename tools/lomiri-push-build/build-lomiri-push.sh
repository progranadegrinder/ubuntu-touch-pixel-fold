#!/bin/bash
# Build lomiri-push-service for arm64 (Ubuntu Touch 24.04-2.x) as .deb packages,
# tests off. The .debs land next to the source folder (../*.deb).
# Usage: ./build-lomiri-push.sh [path-to-source]   (default: ~/dev/ubports-refs/lomiri-push-service)
set -euo pipefail
SRC="$(realpath "${1:-$HOME/dev/ubports-refs/lomiri-push-service}")"
PARENT="$(dirname "$SRC")"
NAME="$(basename "$SRC")"
HERE="$(cd "$(dirname "$0")" && pwd)"
grep -v '<!nocheck>' "$SRC/debian/control" > "$HERE/control"
docker build --platform linux/arm64 -t lomiri-push-build-arm64 "$HERE"
docker run --rm --platform linux/arm64 -u "$(id -u):$(id -g)" -e HOME=/tmp \
    -e DEB_BUILD_OPTIONS="nocheck parallel=$(nproc)" \
    -v "$PARENT":/work lomiri-push-build-arm64 bash -c "
  set -e
  cd /work/$NAME
  dpkg-buildpackage -b -us -uc -d
"
echo "Built packages:"
ls -1 "$PARENT"/lomiri-push-service*_arm64.deb
