#!/bin/bash
set -Eeuo pipefail

# Cleanly removes persistent Pixel Fold 120 Hz overrides and restores stock graphics.
readonly UNIT=/etc/systemd/system/felix-display-120hz.service
readonly USER_RUNTIME=/run/user/32011
readonly USER_BUS=unix:path=/run/user/32011/bus
readonly GREETER=lomiri-full-greeter.service
readonly MALIIT=maliit-server.service
readonly TARGETS=(
  /usr/share/lomiri/Rotation/RotationStates.qml
  /usr/share/lomiri/OrientedShell.qml
  /usr/lib/aarch64-linux-gnu/qt6/plugins/platforms/libqpa-ubuntumirclient.so
  /usr/lib/aarch64-linux-gnu/qt5/plugins/platforms/libqpa-ubuntumirclient.so
  /system/lib64/libhwc2_compat_layer.so
  /usr/lib/aarch64-linux-gnu/libhwc2.so.1.0.0
  /usr/lib/aarch64-linux-gnu/mir1/server-platform/graphics-android2.so.16
)

[[ $(id -u) == 0 ]] || { echo 'Run from authenticated root shell.' >&2; exit 1; }
mounted() { findmnt -rn -M "$1" >/dev/null 2>&1; }
userctl() {
  runuser -u phablet -- env HOME=/home/phablet XDG_RUNTIME_DIR="$USER_RUNTIME" \
    DBUS_SESSION_BUS_ADDRESS="$USER_BUS" systemctl --user "$@"
}

systemctl disable felix-display-120hz.service 2>/dev/null || true
rm -f "$UNIT"
systemctl daemon-reload

userctl mask --runtime "$GREETER"
systemctl stop lightdm.service || true
userctl stop "$MALIIT" || true
userctl stop "$GREETER" || true

for ((attempt=1; attempt<=60; ++attempt)); do
  busy=0
  for t in "${TARGETS[@]}"; do
    for proc in /proc/[0-9]*; do
      [[ -r "$proc/maps" ]] || continue
      if grep -Fq "$t" "$proc/maps" 2>/dev/null; then busy=1; break 2; fi
    done
  done
  (( busy == 0 )) && break
  sleep 1
done

for t in "${TARGETS[@]}"; do
  if mounted "$t"; then umount "$t"; fi
done

echo '146cf674cde6fe8590f8150b0f7120a17083e7ef32724be38f7752b30dbdb18b  /usr/lib/aarch64-linux-gnu/mir1/server-platform/graphics-android2.so.16' | sha256sum -c -
echo 'c474dc437b3a4f6720d435923fa2a2d2aee11bc8c21dfd4ac7f9e70bcee4db7d  /usr/lib/aarch64-linux-gnu/libhwc2.so.1.0.0' | sha256sum -c -
echo '1363f8518228042169f2bc5d25642e7f52e726dd4d36c285f8662a7d70cfe5a0  /system/lib64/libhwc2_compat_layer.so' | sha256sum -c -

systemctl start lightdm.service
for ((n=0; n<120; ++n)); do
  systemctl is-active --quiet lightdm.service && [[ -S /run/mir_socket ]] && break
  sleep 1
done
userctl unmask --runtime "$GREETER"
userctl start "$GREETER"
userctl start "$MALIIT" || true
echo 'Persistent 120 Hz overrides removed and stock graphics restored.'
