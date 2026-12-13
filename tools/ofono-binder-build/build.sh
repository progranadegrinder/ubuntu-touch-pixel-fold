#!/bin/bash
# Build ofono-binder-plugin (upstream mer-hybris, same version as the phone)
# for arm64 with the felix patches in patches/; the plugin .so goes to out/.
# Usage: ./build.sh [version]   (default 1.1.33 = ofono-binder-plugin 1.1.33-0ubports1)
set -euo pipefail
VER="${1:-1.1.33}"
HERE="$(cd "$(dirname "$0")" && pwd)"
SRC="$HERE/src-$VER"
if [ ! -d "$SRC" ]; then
    git clone -q https://github.com/mer-hybris/ofono-binder-plugin.git "$SRC"
    git -C "$SRC" checkout -q "$VER"
    for p in "$HERE"/patches/*.patch; do echo "applying $p"; git -C "$SRC" apply "$p"; done
fi
docker build --platform linux/arm64 -t ofono-binder-build-arm64 "$HERE"
mkdir -p "$HERE/out"
docker run --rm --platform linux/arm64 -u "$(id -u):$(id -g)" -v "$SRC":/src ofono-binder-build-arm64 bash -c '
  set -e
  echo "ofono plugindir: $(pkg-config ofono --variable=plugindir)"
  make -j"$(nproc)" release
'
cp -v "$(find "$SRC/build/release" -name binderplugin.so | head -1)" "$HERE/out/"
ls -l "$HERE/out"
