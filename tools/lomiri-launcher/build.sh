#!/bin/sh
# Build only Lomiri's launcher QML plugin (libLomiriLauncher-qml.so, package
# lomiri-private) for the phone: Ubuntu Touch 24.04-2.x, arm64, in a noble
# container under qemu, with the felix patches applied.
#
# Inputs:  ~/dev/lomiri                 (git clone, branch ubports/24.04-2.x)
#          ~/dev/audio-xml/ubports-apt  (the phone's /etc/apt, extracted)
#          this directory's *.patch
# Output:  ./out/libLomiriLauncher-qml.so
set -eu

HERE=$(cd "$(dirname "$0")" && pwd)
SRC=$HOME/dev/lomiri
APT=$HOME/dev/audio-xml/ubports-apt
OUT=$HERE/out
mkdir -p "$OUT"

docker run --rm --platform linux/arm64 \
    -v "$SRC":/src:ro -v "$APT":/apt:ro -v "$HERE":/patches:ro -v "$OUT":/out \
    ubuntu:24.04 bash -euxc '
        cp /apt/etc/apt/sources.list.d/ubports.list /etc/apt/sources.list.d/
        cp /apt/etc/apt/preferences.d/ubports.pref /etc/apt/preferences.d/
        cp /apt/etc/apt/trusted.gpg.d/ubports.gpg /etc/apt/trusted.gpg.d/
        export DEBIAN_FRONTEND=noninteractive
        apt-get update
        apt-get install -y --no-install-recommends \
            build-essential devscripts equivs git ca-certificates
        cp -a /src /build && cd /build
        git config --global --add safe.directory "*"
        git log --oneline -1
        for p in /patches/*.patch; do git apply "$p"; done
        git diff --stat
        mk-build-deps -i -r -t "apt-get -y --no-install-recommends" debian/control
        eval "$(dpkg-buildflags --export=sh)"
        mkdir obj && cd obj
        cmake .. -DCMAKE_BUILD_TYPE=None -DCMAKE_INSTALL_PREFIX=/usr \
            -DCMAKE_INSTALL_LIBDIR=lib/aarch64-linux-gnu \
            -DCMAKE_INSTALL_LOCALSTATEDIR=/var \
            -DDISPLAYED_DISTRO_NAME="Ubuntu Touch" \
            -DENABLE_UBUNTU_ACCOUNTSSERVICE=ON -DNO_TESTS=ON
        make -j"$(nproc)" LomiriLauncher-qml
        f=$(find . -name libLomiriLauncher-qml.so | head -1)
        strip --strip-unneeded -o /out/libLomiriLauncher-qml.so "$f"
        dpkg-query -W qtbase5-dev liblomiri-app-launch-dev 2>/dev/null > /out/build-deps.txt || true
    '
md5sum "$OUT/libLomiriLauncher-qml.so"
