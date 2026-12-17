#!/bin/bash
# Coordinated, reversible persistent installation of Pixel Fold native 120 Hz v5 stack:
#   - Mir v5 (cold-boot configured refresh rate, respects ~/.config/felix-refresh-rate, default 120 Hz)
#   - libhybris HWC2 + Android compat layer
#   - QtUbuntu Qt5 & Qt6 refreshRate() fixes
#   - QtMir runtime 60/120 Hz toggle (libqt5mir1server.so.1)
#   - Qt5Quick dynamic QScreen::refreshRateChanged + drift-free pacing (libQt5Quick.so.5.15.13)
#   - Lomiri fold orientation settle fix (OrientedShell.qml + RotationStates.qml)
# Zero rootfs edits. Preserves verified v4 installation under /userdata/felix-overrides/display-120hz-v4-backup/.
# FPS HUD is NOT installed (remains optional and disabled by default).
set -Eeuo pipefail

[[ $(id -u) == 0 ]] || { echo 'Run from authenticated root shell.' >&2; exit 1; }

readonly DIR=/userdata/felix-overrides/display-120hz
readonly V4_BACKUP=/userdata/felix-overrides/display-120hz-v4-backup
readonly UNIT=/etc/systemd/system/felix-display-120hz.service

# Existing verified v4 persistent artifacts reused directly from $DIR
readonly HWC_SHA=583d1a0e58c78725359554cdb17718f97e6efb50265cdbab639845456273c2ba
readonly COMPAT_SHA=092c1ccb4e68669f3bb145e7925849f8c81bba72dd1ca0fdaf0f7a31d8351012
readonly QPA5_SHA=f53a4d889c7700d120db8f69124ee06cd5bd7a17b84b58667c9f6a238f55c67b
readonly QPA6_SHA=19395e554f9b3049af9c9a07a3bf0d18a0a4a4da4aa45b5317349918e2ccdd92
readonly OS_SHA=16716d1e88d14d5c33c8f73ff19642a47208d79e6f8a573e5f882e2f05385515
readonly RS_SHA=294913177028bfa9cbd2ba0ae2e046df4981d4f66b5442486c8c43a78ebf993d

# New verified Phase 2 + Phase 3 artifacts staged in /home/phablet/
readonly GFX_V5_SRC=/home/phablet/graphics-android2.v5.so.16
readonly GFX_V5_SHA=e631fceabe851299b5c04047aaf19d05f045584bfaec7c5e5ea0dd4b5e414693
readonly QTMIR_SRC=/home/phablet/libqt5mir1server.toggle.so.1
readonly QTMIR_SHA=822eb32c3d638fc37eff7f48f721beae5bdab41ab4e14f2188a9032de8e77679
readonly QT5QUICK_SRC=/home/phablet/libQt5Quick.dynamic.so.5.15.13
readonly QT5QUICK_SHA=3680d00c9f3297254c1d98a6a5f122ecbea1ca6e0d2f535c43b5bbbeb6409dd3
readonly CLI_SRC=/home/phablet/felix-refresh-rate
readonly CLI_SHA=ab2b936e7430f8dc62a9b6f7e12e50008b4cd299763fc044d7990c78c847d27c

echo '== Step 1: Verify existing persistent v4 artifacts =='
sha256sum -c "$DIR/SHA256SUMS"

if [ ! -d "$V4_BACKUP" ]; then
    echo "== Step 2: Preserving verified v4 backup at $V4_BACKUP =="
    mkdir -p -m 0755 "$V4_BACKUP"
    cp -a "$DIR/"* "$V4_BACKUP/"
    sed -i "s|$DIR|$V4_BACKUP|g" "$V4_BACKUP/SHA256SUMS"
    sha256sum -c "$V4_BACKUP/SHA256SUMS"
else
    echo "== Step 2: Existing v4 backup preserved at $V4_BACKUP (verifying) =="
    sha256sum -c "$V4_BACKUP/SHA256SUMS"
fi

echo '== Step 3: Verify staged Phase 2 & Phase 3 artifacts =='
echo "$GFX_V5_SHA  $GFX_V5_SRC" | sha256sum -c -
echo "$QTMIR_SHA  $QTMIR_SRC" | sha256sum -c -
echo "$QT5QUICK_SHA  $QT5QUICK_SRC" | sha256sum -c -
echo "$CLI_SHA  $CLI_SRC" | sha256sum -c -

echo '== Step 4: Stage coordinated v5 persistent artifacts on /userdata =='
STAGE_DIR="${DIR}.staging"
rm -rf "$STAGE_DIR"
mkdir -p -m 0755 "$STAGE_DIR"

install -o root -g root -m 0755 "$GFX_V5_SRC" "$STAGE_DIR/graphics-android2.so.16"
install -o root -g root -m 0755 "$V4_BACKUP/libhwc2.so.1.0.0" "$STAGE_DIR/libhwc2.so.1.0.0"
install -o root -g root -m 0755 "$V4_BACKUP/libhwc2_compat_layer.so" "$STAGE_DIR/libhwc2_compat_layer.so"
install -o root -g root -m 0755 "$V4_BACKUP/libqpa-ubuntumirclient-qt5.so" "$STAGE_DIR/libqpa-ubuntumirclient-qt5.so"
install -o root -g root -m 0755 "$V4_BACKUP/libqpa-ubuntumirclient-qt6.so" "$STAGE_DIR/libqpa-ubuntumirclient-qt6.so"
install -o root -g root -m 0755 "$QTMIR_SRC" "$STAGE_DIR/libqt5mir1server.so.1"
install -o root -g root -m 0755 "$QT5QUICK_SRC" "$STAGE_DIR/libQt5Quick.so.5.15.13"
install -o root -g root -m 0644 "$V4_BACKUP/OrientedShell.qml" "$STAGE_DIR/OrientedShell.qml"
install -o root -g root -m 0644 "$V4_BACKUP/RotationStates.qml" "$STAGE_DIR/RotationStates.qml"
install -o root -g root -m 0755 "$CLI_SRC" "$STAGE_DIR/felix-refresh-rate"

cat > "$STAGE_DIR/SHA256SUMS" <<EOF
$GFX_V5_SHA  $DIR/graphics-android2.so.16
$HWC_SHA  $DIR/libhwc2.so.1.0.0
$COMPAT_SHA  $DIR/libhwc2_compat_layer.so
$QPA5_SHA  $DIR/libqpa-ubuntumirclient-qt5.so
$QPA6_SHA  $DIR/libqpa-ubuntumirclient-qt6.so
$QTMIR_SHA  $DIR/libqt5mir1server.so.1
$QT5QUICK_SHA  $DIR/libQt5Quick.so.5.15.13
$OS_SHA  $DIR/OrientedShell.qml
$RS_SHA  $DIR/RotationStates.qml
$CLI_SHA  $DIR/felix-refresh-rate
EOF
chmod 0644 "$STAGE_DIR/SHA256SUMS"

cat > "$STAGE_DIR/apply.sh" <<'EOF'
#!/bin/bash
set -Eeuo pipefail

readonly DIR=/userdata/felix-overrides/display-120hz
# Coordinated integrity check: abort with zero partial mounts if any hash fails.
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
bind_ro "$DIR/libqt5mir1server.so.1" /usr/lib/aarch64-linux-gnu/libqt5mir1server.so.1
bind_ro "$DIR/libQt5Quick.so.5.15.13" /usr/lib/aarch64-linux-gnu/libQt5Quick.so.5.15.13
bind_ro "$DIR/OrientedShell.qml" /usr/share/lomiri/OrientedShell.qml
bind_ro "$DIR/RotationStates.qml" /usr/share/lomiri/Rotation/RotationStates.qml
EOF
chmod 0755 "$STAGE_DIR/apply.sh"

# Atomically move staged files into $DIR (new inodes on /userdata; running processes stay safe on old inodes until reboot)
mv -f "$STAGE_DIR/"* "$DIR/"
rm -rf "$STAGE_DIR"

echo '== Step 5: Verify all 10 persistent artifacts on /userdata =='
sha256sum -c "$DIR/SHA256SUMS"

cat > "$UNIT" <<'EOF'
[Unit]
Description=Pixel Fold native 120 Hz v5 display, runtime refresh toggle, and fold-transition overrides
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

# Cancel temporary experimental rollback timers now that coordinated persistent v5 is verified
systemctl stop felix-mir-v5-rollback.timer felix-qt5quick-rollback.timer felix-qtmir-toggle-rollback.timer 2>/dev/null || true
systemctl reset-failed felix-mir-v5-rollback.timer felix-qt5quick-rollback.timer felix-qtmir-toggle-rollback.timer 2>/dev/null || true

echo '== Persistent v5 installation complete =='
systemctl is-enabled felix-display-120hz.service
echo "v4 backup preserved at: $V4_BACKUP"
echo 'Reboot now to verify coordinated cold-boot activation of all 9 overlays.'
echo 'To restore v4 anytime: /bin/bash /home/phablet/restore-persistent-display-v4.sh'
echo 'To uninstall completely: /bin/bash /home/phablet/uninstall-persistent-display-120hz-v5.sh'
