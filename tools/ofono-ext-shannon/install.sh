#!/bin/sh
# Run on the phone as root, from the folder with shannonext.so:
#   sudo sh install.sh            install, then reboot
#   sudo sh install.sh remove     undo everything, then reboot
set -e
PLUGINS=/usr/lib/aarch64-linux-gnu/ofono-sailfish/plugins
CONFD=/etc/ofono/binder.d
CONF=$CONFD/zz-shannon.conf
MODEM=/ril_0
cd "$(dirname "$0")"
[ "$(id -u)" = 0 ] || { echo "run with sudo"; exit 1; }

mount -o remount,rw /
if [ "$1" = remove ]; then
    rm -f "$PLUGINS/shannonext.so" "$CONF" /usr/local/bin/felix-ims-ctl /usr/local/bin/felix-call-diag /run/ofono-ims
    sync
    echo "Removed. Reboot the phone."
    exit 0
fi

[ -f "$PLUGINS/binderplugin.so" ] || { echo "no binderplugin.so in $PLUGINS"; exit 1; }
# Name of the slot section that has "path = /ril_0"
SECTION=$(cat $(ls $CONFD/*.conf | grep -v zz-shannon) | awk -v m="$MODEM" '
    /^[ \t]*\[/ { gsub(/[][ \t\r]/, ""); s = $0; next }
    /^[ \t]*path[ \t]*=/ { v = $0; sub(/^[^=]*=[ \t]*/, "", v); sub(/[ \t\r]*$/, "", v); if (v == m) { print s; exit } }')
[ -n "$SECTION" ] || { echo "no slot with path = $MODEM in $CONFD"; exit 1; }

# A new file and a rename: the running ofono may have the old one mapped
cp shannonext.so "$PLUGINS/.shannonext.new"
chmod 644 "$PLUGINS/.shannonext.new"
mv -f "$PLUGINS/.shannonext.new" "$PLUGINS/shannonext.so"
mkdir -p /usr/local/bin
cp felix-ims-ctl /usr/local/bin/felix-ims-ctl
chmod 755 /usr/local/bin/felix-ims-ctl
if [ -f felix-call-diag ]; then
    cp felix-call-diag /usr/local/bin/felix-call-diag
    chmod 755 /usr/local/bin/felix-call-diag
fi
cat > "$CONF" <<C
# VoLTE test extension. It only registers while /run/ofono-ims exists
# (felix-ims-ctl on), so it is always off after a reboot.
[$SECTION]
extPlugin = shannon:flag=/run/ofono-ims
C
sync
echo "Installed for [$SECTION]. Reboot the phone, then: sudo felix-ims-ctl status"
