#!/bin/bash
# Build the Shannon IMS extension for ofono-binder-plugin (arm64) and run the
# state machine test. Needs tools/ofono-binder-build/build.sh to have run once
# (container image and plugin source).
set -euo pipefail
VER="${1:-1.1.33}"
HERE="$(cd "$(dirname "$0")" && pwd)"
PLUGIN="$HERE/../ofono-binder-build/src-$VER"
IMAGE=ofono-binder-build-arm64
if [ ! -f "$PLUGIN/lib/build/release/libofonobinderpluginext.so.1" ] || ! docker image inspect "$IMAGE" >/dev/null 2>&1; then
    "$HERE/../ofono-binder-build/build.sh" "$VER"
fi
mkdir -p "$HERE/out"
docker run --rm --platform linux/arm64 -u "$(id -u):$(id -g)" -v "$HERE":/src -v "$PLUGIN":/plugin:ro "$IMAGE" bash -c '
  set -e
  PKGS="ofono libgbinder-radio libgbinder libglibutil gobject-2.0 glib-2.0 dbus-1"
  CFLAGS="-O2 -g -Wall -fPIC -fvisibility=hidden -Isrc -I/plugin/lib/include $(pkg-config --cflags $PKGS)"
  gcc $CFLAGS -shared src/*.c -o out/shannonext.so \
      /plugin/lib/build/release/libofonobinderpluginext.so.1 \
      $(pkg-config --libs libgbinder gobject-2.0 glib-2.0 dbus-1)
  strip out/shannonext.so
  gcc -w $CFLAGS test/test_ims.c test/fake_client.c test/fake_pdn.c src/shannon_ims.c src/shannon_msg.c \
      src/shannon_call.c src/shannon_sms.c /plugin/lib/src/binder_ext_{ims,call,sms}.c -o /tmp/test_ims $(pkg-config --libs gobject-2.0 glib-2.0)
  echo "tests (about 2.5 minutes) ..."
  /tmp/test_ims | grep -E "^(ok|not ok)"
'
ls -l "$HERE/out"
