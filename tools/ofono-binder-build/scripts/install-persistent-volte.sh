#!/bin/sh
# Persistent, reversible, service-private installation of the felix-ims
# ofono-binder-plugin on Ubuntu Touch (zero rootfs edits).
#
# Usage:
#   sudo ./install-persistent-volte.sh \
#       --plugin /path/to/binderplugin.so \
#       --config /path/to/ims-104-config.txt \
#       [--modem /ril_1]
#
# Stores artifacts under /userdata/felix-overrides/volte/ and binds them only
# inside ofono.service via /etc/systemd/system/ofono.service.d/50-felix-volte.conf.
# Preserves the stock binderplugin.so and backs up any previous drop-in for rollback.
set -eu

plugin_src=""
config_src=""
modem_path="${FELIX_MODEM:-/ril_1}"
script_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
helper_src="$script_dir/graceful-ofono-restart.sh"

while [ $# -gt 0 ]; do
    case "$1" in
        --plugin) shift; plugin_src="${1:?--plugin requires a file path}" ;;
        --config) shift; config_src="${1:?--config requires a file path}" ;;
        --modem)  shift; modem_path="${1:?--modem requires /ril_0 or /ril_1}" ;;
        *)
            echo "Usage: $0 --plugin <binderplugin.so> --config <ims-104-config.txt> [--modem /ril_0|/ril_1]" >&2
            exit 2
            ;;
    esac
    shift
done

test -r "$plugin_src" || { echo "Missing readable --plugin file: $plugin_src" >&2; exit 1; }
test -r "$config_src" || { echo "Missing readable --config file: $config_src" >&2; exit 1; }
test -r "$helper_src" || { echo "Missing graceful-ofono-restart.sh next to installer: $helper_src" >&2; exit 1; }

base=/userdata/felix-overrides
volte_dir=$base/volte
volte_bin=$volte_dir/binderplugin-felix-ims.so
helper_bin=$volte_dir/graceful-ofono-restart.sh
ims_cfg=$volte_dir/ims-104-config.txt
felix_conf=$volte_dir/felix.conf

ofono_dropdir=/etc/systemd/system/ofono.service.d
ofono_dropin=$ofono_dropdir/50-felix-volte.conf
ofono_dropin_bak=$volte_dir/50-felix-volte.conf.prev.bak

ofono_target=/usr/lib/aarch64-linux-gnu/ofono-sailfish/plugins/binderplugin.so
felix_conf_target=/etc/ofono/binder.d/felix.conf

hash() { sha256sum "$1" | cut -d ' ' -f 1; }
plugin_hash=$(hash "$plugin_src")

rollback_ofono() {
    if [ -f "$ofono_dropin_bak" ]; then
        cp -a "$ofono_dropin_bak" "$ofono_dropin"
        echo "Restored previous persistent 50-felix-volte.conf." >&2
    else
        rm -f "$ofono_dropin"
        echo "Removed 50-felix-volte.conf; stock oFono restored." >&2
    fi
    if [ -x "$helper_bin" ]; then
        "$helper_bin" --modem "$modem_path" || { systemctl daemon-reload; systemctl restart ofono || true; }
    else
        systemctl daemon-reload
        systemctl restart ofono || true
    fi
}

mkdir -p "$volte_dir" "$ofono_dropdir"
chmod 0755 "$base" "$volte_dir"

install -o root -g root -m 0644 "$plugin_src" "$volte_bin"
test "$(hash "$volte_bin")" = "$plugin_hash"
install -o root -g root -m 0755 "$helper_src" "$helper_bin"

grep '^104:' "$config_src" > "$ims_cfg.tmp"
test "$(wc -l < "$ims_cfg.tmp")" -eq 2 || {
    rm -f "$ims_cfg.tmp"
    echo "Expected exactly two 104: records in $config_src." >&2
    exit 1
}
install -o root -g radio -m 0640 "$ims_cfg.tmp" "$ims_cfg"
rm -f "$ims_cfg.tmp"

# Attach extPlugin = felix-ims:config=<ims_cfg> to the requested modem section.
slot_section=$(printf '%s' "$modem_path" | sed 's|^/||')
awk -v sec="[$slot_section]" -v line="extPlugin = felix-ims:config=$ims_cfg" '
    BEGIN { in_sec = 0; added = 0 }
    /^extPlugin[[:space:]]*=/ && in_sec { next }
    /^\[/ {
        if (in_sec && !added) { print line; added = 1 }
        in_sec = ($0 == sec)
    }
    { print }
    END {
        if (!added) {
            if (!in_sec) print "\n" sec
            print line
        }
    }
' "$felix_conf_target" > "$felix_conf.tmp"
install -o root -g root -m 0644 "$felix_conf.tmp" "$felix_conf"
rm -f "$felix_conf.tmp"

if [ -f "$ofono_dropin" ]; then
    cp -a "$ofono_dropin" "$ofono_dropin_bak"
fi
rm -f /run/systemd/system/ofono.service.d/zzzzz-felix-*.conf

printf '%s\n' \
    '[Service]' \
    'Environment=OFONO_BINDER_MATCH_ALL=1' \
    'BindReadOnlyPaths=' \
    "BindReadOnlyPaths=$volte_bin:$ofono_target:rbind" \
    "BindReadOnlyPaths=$felix_conf:$felix_conf_target:rbind" > "$ofono_dropin.tmp"
chmod 0644 "$ofono_dropin.tmp"
mv "$ofono_dropin.tmp" "$ofono_dropin"

if ! "$helper_bin" --modem "$modem_path" || ! systemctl is-active --quiet ofono; then
    echo "Graceful oFono restart failed; rolling back." >&2
    rollback_ofono
    exit 1
fi

registered=0
i=0
while [ "$i" -lt 120 ]; do
    props=$(busctl --system call org.ofono "$modem_path" \
        org.ofono.IpMultimediaSystem GetProperties 2>/dev/null || true)
    if printf '%s\n' "$props" | grep -Fq '"Registered" b true' &&
       printf '%s\n' "$props" | grep -Fq '"VoiceCapable" b true'; then
        registered=1
        break
    fi
    sleep 1
    i=$((i + 1))
done
if [ "$registered" -ne 1 ]; then
    echo "IMS registration/capability verification failed on $modem_path after ${i}s; rolling back." >&2
    rollback_ofono
    exit 1
fi

pid=$(systemctl show ofono -p MainPID --value)
mapped_hash=$(hash "/proc/$pid/root$ofono_target")
if [ "$mapped_hash" != "$plugin_hash" ]; then
    echo "Loaded plugin hash mismatch; rolling back." >&2
    rollback_ofono
    exit 1
fi

echo "Persistent felix-ims VoLTE installed and verified on $modem_path (pid=$pid, sha256=$mapped_hash)."
echo "IMS Registered=true VoiceCapable=true (after ${i}s)."
