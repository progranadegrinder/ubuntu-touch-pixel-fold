#!/bin/bash
# Restore the previously verified persistent v4 display-120hz installation from
# /userdata/felix-overrides/display-120hz-v4-backup/.
set -Eeuo pipefail

[[ $(id -u) == 0 ]] || { echo 'Run from authenticated root shell.' >&2; exit 1; }

readonly DIR=/userdata/felix-overrides/display-120hz
readonly V4_BACKUP=/userdata/felix-overrides/display-120hz-v4-backup

[ -d "$V4_BACKUP" ] || { echo "ERROR: v4 backup not found at $V4_BACKUP" >&2; exit 1; }

echo '== Verify v4 backup SHA-256 sums =='
sha256sum -c "$V4_BACKUP/SHA256SUMS"

STAGE_DIR="${DIR}.v4restore"
rm -rf "$STAGE_DIR"
mkdir -p -m 0755 "$STAGE_DIR"
cp -a "$V4_BACKUP/"* "$STAGE_DIR/"
sed -i "s|$V4_BACKUP|$DIR|g" "$STAGE_DIR/SHA256SUMS"
rm -f "$DIR/libqt5mir1server.so.1" "$DIR/libQt5Quick.so.5.15.13" "$DIR/felix-refresh-rate"
mv -f "$STAGE_DIR/"* "$DIR/"
rm -rf "$STAGE_DIR"
sha256sum -c "$DIR/SHA256SUMS"

echo '== Restored persistent v4 files under /userdata/felix-overrides/display-120hz =='
echo 'Reboot to activate the restored v4 stack cleanly.'
