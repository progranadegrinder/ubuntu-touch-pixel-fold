#!/bin/bash
# Cleanly disable and remove the persistent v5 display-120hz service (reverts to stock on reboot).
# Preserves /userdata/felix-overrides/display-120hz-v4-backup unless --purge is passed.
set -Eeuo pipefail

[[ $(id -u) == 0 ]] || { echo 'Run from authenticated root shell.' >&2; exit 1; }

readonly UNIT=/etc/systemd/system/felix-display-120hz.service
readonly DIR=/userdata/felix-overrides/display-120hz
readonly V4_BACKUP=/userdata/felix-overrides/display-120hz-v4-backup

systemctl disable felix-display-120hz.service 2>/dev/null || true
rm -f "$UNIT"
systemctl daemon-reload

if [ "${1:-}" = "--purge" ]; then
    rm -rf "$DIR" "$V4_BACKUP"
    echo 'Removed service and purged /userdata/felix-overrides/display-120hz*.'
else
    echo "Disabled and removed $UNIT. Preserved backup files on /userdata (pass --purge to remove)."
fi
echo 'Reboot to return cleanly to 100% stock graphics.'
