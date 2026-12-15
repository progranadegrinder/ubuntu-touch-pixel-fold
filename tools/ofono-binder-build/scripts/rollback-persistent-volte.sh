#!/bin/sh
# Roll back the persistent felix-ims oFono override.
#
# Modes:
#   --to-previous : Restore the backed-up previous 50-felix-volte.conf drop-in.
#   --to-stock    : Remove 50-felix-volte.conf and restore stock oFono (default).
set -eu

mode="--to-stock"
modem_path="${FELIX_MODEM:-/ril_1}"

while [ $# -gt 0 ]; do
    case "$1" in
        --to-previous|--to-stock) mode="$1" ;;
        --modem) shift; modem_path="${1:?--modem requires /ril_0 or /ril_1}" ;;
        *)
            echo "Usage: $0 [--to-stock | --to-previous] [--modem /ril_0|/ril_1]" >&2
            exit 2
            ;;
    esac
    shift
done

volte_dir=/userdata/felix-overrides/volte
helper_bin=$volte_dir/graceful-ofono-restart.sh
ofono_dropin=/etc/systemd/system/ofono.service.d/50-felix-volte.conf
ofono_dropin_bak=$volte_dir/50-felix-volte.conf.prev.bak

restart_ofono() {
    if [ -x "$helper_bin" ]; then
        "$helper_bin" --modem "$modem_path" || { systemctl daemon-reload; systemctl restart ofono; }
    else
        systemctl daemon-reload
        systemctl restart ofono
    fi
}

rm -f /run/systemd/system/ofono.service.d/zzzzz-felix-*.conf

case "$mode" in
    --to-previous)
        test -f "$ofono_dropin_bak" || {
            echo "No previous drop-in backup at $ofono_dropin_bak; use --to-stock." >&2
            exit 1
        }
        cp -a "$ofono_dropin_bak" "$ofono_dropin"
        restart_ofono
        echo "Restored previous persistent VoLTE override."
        ;;
    --to-stock)
        rm -f "$ofono_dropin"
        restart_ofono
        echo "Stock oFono restored (/userdata/felix-overrides preserved)."
        ;;
esac
