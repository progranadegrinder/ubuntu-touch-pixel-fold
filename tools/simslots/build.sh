#!/bin/bash
# Build felix-simslots for arm64 (Ubuntu 24.04 container). Output: out/felix-simslots
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
mkdir -p "$HERE/out"
docker run --rm --platform linux/arm64 -u 0 -v "$HERE":/src -w /src ubuntu:24.04 bash -c '
  set -e
  export DEBIAN_FRONTEND=noninteractive
  apt-get update -qq
  apt-get install -y -qq --no-install-recommends build-essential pkg-config git ca-certificates libglib2.0-dev >/dev/null
  for repo in sailfishos/libglibutil mer-hybris/libgbinder; do
    git clone -q --depth=1 https://github.com/$repo.git /tmp/$(basename $repo)
    make -s -C /tmp/$(basename $repo) LIBDIR=/usr/lib/aarch64-linux-gnu release pkgconfig >/dev/null
    make -s -C /tmp/$(basename $repo) LIBDIR=/usr/lib/aarch64-linux-gnu install install-dev >/dev/null
  done
  gcc -O2 -Wall -o out/felix-simslots felix-simslots.c $(pkg-config --cflags --libs libgbinder glib-2.0)
  chown '"$(id -u):$(id -g)"' out/felix-simslots
'
ls -l "$HERE/out/felix-simslots"
