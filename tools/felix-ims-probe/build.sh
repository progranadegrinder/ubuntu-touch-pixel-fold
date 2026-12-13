#!/bin/bash
# Build felix-ims-probe for arm64 (Ubuntu Touch 24.04-2.x) with libgbinder.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
docker build --platform linux/arm64 -t felix-ims-probe-build "$HERE"
docker run --rm --platform linux/arm64 -u "$(id -u):$(id -g)" -v "$HERE":/src felix-ims-probe-build \
    sh -c 'gcc -O2 -Wall -o felix-ims-probe felix-ims-probe.c $(pkg-config --cflags --libs libgbinder glib-2.0) && strip felix-ims-probe'
ls -l "$HERE/felix-ims-probe"
