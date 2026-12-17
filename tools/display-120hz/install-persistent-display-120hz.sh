#!/bin/bash
set -Eeuo pipefail

# Persistent, reversible installation of Pixel Fold native 120 Hz + fold-transition fix.
# Stores verified artifacts under /userdata/felix-overrides/display-120hz/ and installs
# /etc/systemd/system/felix-display-120hz.service (Before=lightdm.service).
# Zero rootfs edits; cleanly removable via uninstall-persistent-display-120hz.sh.

readonly DIR=/userdata/felix-overrides/display-120hz
readonly UNIT=/etc/systemd/system/felix-display-120hz.service

readonly GFX_SRC=/home/phablet/graphics-android2.v4.so.16
readonly GFX_SHA=390ea2b6f8ea7d5a2eb170702ee3c7911e26281f709085f726b3c3829cc6bda1
readonly GFX_DST=/usr/lib/aarch64-linux-gnu/mir1/server-platform/graphics-android2.so.16

readonly HWC_SRC=/tmp/libhwc2.so.1.0.0
readonly HWC_SHA=583d1a0e58c78725359554cdb17718f97e6efb50265cdbab639845456273c2ba
readonly HWC_DST=/usr/lib/aarch64-linux-gnu/libhwc2.so.1.0.0

readonly COMPAT_SRC=/tmp/libhwc2_compat_layer.so
readonly COMPAT_SHA=092c1ccb4e68669f3bb145e7925849f8c81bba72dd1ca0fdaf0f7a31d8351012
readonly COMPAT_DST=/system/lib64/libhwc2_compat_layer.so

readonly QPA5_SRC=/home/phablet/libqpa-ubuntumirclient.refresh-fix.so
readonly QPA5_SHA=f53a4d889c7700d120db8f69124ee06cd5bd7a17b84b58667c9f6a238f55c67b
readonly QPA5_DST=/usr/lib/aarch64-linux-gnu/qt5/plugins/platforms/libqpa-ubuntumirclient.so

readonly QPA6_SRC=/home/phablet/libqpa-ubuntumirclient-qt6.refresh-fix.so
readonly QPA6_SHA=19395e554f9b3049af9c9a07a3bf0d18a0a4a4da4aa45b5317349918e2ccdd92
readonly QPA6_DST=/usr/lib/aarch64-linux-gnu/qt6/plugins/platforms/libqpa-ubuntumirclient.so

readonly OS_SRC=/home/phablet/OrientedShell.qml
readonly OS_SHA=16716d1e88d14d5c33c8f73ff19642a47208d79e6f8a573e5f882e2f05385515
readonly OS_DST=/usr/share/lomiri/OrientedShell.qml

readonly RS_SRC=/home/phablet/RotationStates.qml
readonly RS_SHA=294913177028bfa9cbd2ba0ae2e046df4981d4f66b5442486c8c43a78ebf993d
readonly RS_DST=/usr/share/lomiri/Rotation/RotationStates.qml

[[ $(id -u) == 0 ]] || { echo 'Run from authenticated root shell.' >&2; exit 1; }

echo '== Verify staged source artifacts =='
echo "$GFX_SHA  $GFX_SRC" | sha256sum -c -
echo "$HWC_SHA  $HWC_SRC" | sha256sum -c -
echo "$COMPAT_SHA  $COMPAT_SRC" | sha256sum -c -
echo "$QPA5_SHA  $QPA5_SRC" | sha256sum -c -
echo "$QPA6_SHA  $QPA6_SRC" | sha256sum -c -
echo "$OS_SHA  $OS_SRC" | sha256sum -c -
echo "$RS_SHA  $RS_SRC" | sha256sum -c -

mkdir -p -m 0755 /userdata/felix-overrides "$DIR"
install -o root -g root -m 0755 "$GFX_SRC" "$DIR/graphics-android2.so.16"
install -o root -g root -m 0755 "$HWC_SRC" "$DIR/libhwc2.so.1.0.0"
install -o root -g root -m 0755 "$COMPAT_SRC" "$DIR/libhwc2_compat_layer.so"
install -o root -g root -m 0755 "$QPA5_SRC" "$DIR/libqpa-ubuntumirclient-qt5.so"
install -o root -g root -m 0755 "$QPA6_SRC" "$DIR/libqpa-ubuntumirclient-qt6.so"
install -o root -g root -m 0644 "$OS_SRC" "$DIR/OrientedShell.qml"
install -o root -g root -m 0644 "$RS_SRC" "$DIR/RotationStates.qml"

cat > "$DIR/SHA256SUMS" <<EOF
$GFX_SHA  $DIR/graphics-android2.so.16
$HWC_SHA  $DIR/libhwc2.so.1.0.0
$COMPAT_SHA  $DIR/libhwc2_compat_layer.so
$QPA5_SHA  $DIR/libqpa-ubuntumirclient-qt5.so
$QPA6_SHA  $DIR/libqpa-ubuntumirclient-qt6.so
$OS_SHA  $DIR/OrientedShell.qml
$RS_SHA  $DIR/RotationStates.qml
EOF
chmod 0644 "$DIR/SHA256SUMS"

echo '== Verify persistent artifacts on /userdata =='
sha256sum -c "$DIR/SHA256SUMS"

cat > "$DIR/apply.sh" <<'EOF'
#!/bin/bash
set -Eeuo pipefail

readonly DIR=/userdata/felix-overrides/display-120hz
sha256sum -c "$DIR/SHA256SUMS"

bind_ro() {
  local src="$1" dst="$2"
  if ! findmnt -rn -M "$dst" >/dev/null 2>&1; then
    mount --bind "$src" "$dst"
    mount -o remount,bind,ro "$dst"
  fi
}

bind_ro "$DIR/libhwc2_compat_layer.so" /system/lib64/libhwc2_compat_layer.so
bind_ro "$DIR/libhwc2.so.1.0.0" /usr/lib/aarch64-linux-gnu/libhwc2.so.1.0.0
bind_ro "$DIR/graphics-android2.so.16" /usr/lib/aarch64-linux-gnu/mir1/server-platform/graphics-android2.so.16
bind_ro "$DIR/libqpa-ubuntumirclient-qt5.so" /usr/lib/aarch64-linux-gnu/qt5/plugins/platforms/libqpa-ubuntumirclient.so
bind_ro "$DIR/libqpa-ubuntumirclient-qt6.so" /usr/lib/aarch64-linux-gnu/qt6/plugins/platforms/libqpa-ubuntumirclient.so
bind_ro "$DIR/OrientedShell.qml" /usr/share/lomiri/OrientedShell.qml
bind_ro "$DIR/RotationStates.qml" /usr/share/lomiri/Rotation/RotationStates.qml
EOF
chmod 0755 "$DIR/apply.sh"

cat > "$UNIT" <<'EOF'
[Unit]
Description=Pixel Fold native 120 Hz display and fold-transition overrides
DefaultDependencies=no
After=local-fs.target android-mount.service
Before=lightdm.service

[Service]
Type=oneshot
RemainAfterExit=yes
ExecStart=/bin/bash /userdata/felix-overrides/display-120hz/apply.sh

[Install]
WantedBy=multi-user.target
EOF
chmod 0644 "$UNIT"

systemctl daemon-reload
systemctl enable felix-display-120hz.service

# Also mount Qt6 plugin immediately if not already mounted.
if ! findmnt -rn -M "$QPA6_DST" >/dev/null 2>&1; then
  mount --bind "$DIR/libqpa-ubuntumirclient-qt6.so" "$QPA6_DST"
  mount -o remount,bind,ro "$QPA6_DST"
fi

# Stop the temporary 45-minute rollback timer now that persistent service is installed.
systemctl stop native120hz-graphics-rollback.timer 2>/dev/null || true

echo '== Persistent 120 Hz installation complete =='
systemctl is-enabled felix-display-120hz.service
echo 'Reboot to verify full cold-boot persistence. To remove: /bin/bash /home/phablet/uninstall-persistent-display-120hz.sh'
