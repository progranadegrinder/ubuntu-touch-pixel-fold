#!/bin/sh
# Build Waydroid Android 16 images for Halium 16 hosts (Google Pixel Fold).
#   ./build.sh sync    # download the sources (~100 GB, run once)
#   ./build.sh build   # build system.img and vendor.img (hours)
#   ./build.sh build-public  # the same without GApps, for the public download (images-public/)
#   ./build.sh shell   # a shell in the build container
# Everything lives in this directory: src/ (sources), ccache/, images/.
set -eu
HERE=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$HERE/src" "$HERE/ccache" "$HERE/images"
docker build -q -t waydroid-a16-builder \
    --build-arg UID="$(id -u)" --build-arg GID="$(id -g)" "$HERE" >/dev/null
docker run --rm -it -v "$HERE":/work -w /work/src waydroid-a16-builder \
    bash /work/inner.sh "${1:-build}"
