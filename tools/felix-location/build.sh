#!/bin/bash
# Build felix-location.dex (felix.FelixLocation) for felix-waydroid-gps.
# Needs: javac (JDK 11+), and from the Android SDK: platforms;android-35 (android.jar)
# and build-tools;35.0.0 (d8). Install them with:
#   sdkmanager --sdk_root=$HOME/Android/Sdk "platforms;android-35" "build-tools;35.0.0"
set -euo pipefail
SDK="${ANDROID_SDK_ROOT:-$HOME/Android/Sdk}"
HERE="$(cd "$(dirname "$0")" && pwd)"
JAR="$SDK/platforms/android-35/android.jar"
D8="$(ls -d "$SDK"/build-tools/*/d8 | sort -V | tail -1)"
OUT="$HERE/out"
rm -rf "$OUT"; mkdir -p "$OUT/classes"
javac --release 11 -cp "$JAR" -d "$OUT/classes" "$HERE/src/felix/FelixLocation.java"
"$D8" --min-api 30 --lib "$JAR" --output "$OUT" "$OUT"/classes/felix/*.class
mv "$OUT/classes.dex" "$OUT/felix-location.dex"
rm -rf "$OUT/classes"
ls -l "$OUT/felix-location.dex"
