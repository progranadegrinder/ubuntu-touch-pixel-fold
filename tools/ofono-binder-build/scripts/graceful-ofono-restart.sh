#!/bin/sh
# Safely quiesce IMS registration before restarting ofono.service.
#
# - Refuses to interrupt an active voice call on /ril_0 or /ril_1 unless --force.
# - Captures the live ofonod PID and exact systemd journal cursor before setting
#   Online=false so verification can never match an older journal entry.
# - Waits for actual IMS teardown completion (Online=false, Registered=false,
#   and "felix IMS: graceful offline finished (complete)").
# - Aborts safely and restores the original Online state if teardown times out
#   or fails (or if --require-teardown is passed and teardown did not complete).
# - Supports both physical SIM (/ril_0) and eSIM (/ril_1) via --modem <path>.
set -eu

force=0
require_teardown=0
modem_path="${FELIX_MODEM:-/ril_1}"

while [ $# -gt 0 ]; do
    case "$1" in
        --force) force=1 ;;
        --require-teardown) require_teardown=1 ;;
        --modem)
            shift
            modem_path="${1:?--modem requires /ril_0 or /ril_1}"
            ;;
        *)
            echo "Usage: $0 [--modem /ril_0|/ril_1] [--require-teardown] [--force]" >&2
            exit 2
            ;;
    esac
    shift
done

restore_online() {
    target_state=$1
    j=0
    while [ "$j" -lt 30 ]; do
        if busctl --system call org.ofono "$modem_path" org.ofono.Modem GetProperties >/dev/null 2>&1; then
            busctl --system call org.ofono "$modem_path" org.ofono.Modem SetProperty sv Online b "$target_state" >/dev/null 2>&1 || true
            return 0
        fi
        sleep 0.2
        j=$((j + 1))
    done
    return 1
}

read_new_logs() {
    pid=$1
    cur=$2
    since=$3
    if [ -n "$cur" ]; then
        journalctl -u ofono _PID="$pid" --after-cursor="$cur" --no-pager 2>/dev/null || true
    else
        journalctl -u ofono _PID="$pid" --since "$since" --no-pager 2>/dev/null || true
    fi
}

orig_online=unknown
if systemctl is-active --quiet ofono; then
    for m in /ril_0 /ril_1; do
        calls=$(busctl --system call org.ofono "$m" org.ofono.VoiceCallManager GetCalls 2>/dev/null || true)
        if [ "$force" -ne 1 ] && [ -n "$calls" ] && [ "$calls" != "a(oa{sv}) 0" ]; then
            echo "Active call present on $m; refusing to restart oFono (pass --force to override)." >&2
            exit 1
        fi
    done

    mprops=$(busctl --system call org.ofono "$modem_path" org.ofono.Modem GetProperties 2>/dev/null || true)
    if printf '%s\n' "$mprops" | grep -Fq '"Online" b true'; then
        orig_online=true
    elif printf '%s\n' "$mprops" | grep -Fq '"Online" b false'; then
        orig_online=false
    fi

    if [ "$orig_online" = "true" ]; then
        running_pid=$(systemctl show -p MainPID --value ofono 2>/dev/null || true)
        teardown_started=$(date --iso-8601=seconds)
        cursor=$(journalctl -u ofono _PID="$running_pid" -n 1 --show-cursor -q 2>/dev/null | sed -n 's/^-- cursor: //p' || true)

        ims_was_reg=0
        iprops_before=$(busctl --system call org.ofono "$modem_path" org.ofono.IpMultimediaSystem GetProperties 2>/dev/null || true)
        if printf '%s\n' "$iprops_before" | grep -Fq '"Registered" b true'; then
            ims_was_reg=1
        fi

        busctl --system call org.ofono "$modem_path" org.ofono.Modem SetProperty sv Online b false >/dev/null 2>&1 || true

        graceful_seen=0
        graceful_complete=0
        graceful_failed=0
        i=0
        while [ "$i" -lt 45 ]; do
            logs=$(read_new_logs "$running_pid" "$cursor" "$teardown_started")
            if printf '%s\n' "$logs" | grep -Fq 'felix IMS: starting graceful pre-offline teardown'; then
                graceful_seen=1
            fi
            if printf '%s\n' "$logs" | grep -Fq 'felix IMS: graceful offline finished (complete)'; then
                graceful_complete=1
            elif printf '%s\n' "$logs" | grep -Fq 'felix IMS: graceful offline finished ('; then
                graceful_failed=1
            fi

            mprops=$(busctl --system call org.ofono "$modem_path" org.ofono.Modem GetProperties 2>/dev/null || true)
            iprops=$(busctl --system call org.ofono "$modem_path" org.ofono.IpMultimediaSystem GetProperties 2>/dev/null || true)
            offline_ok=0
            ims_off=0
            if [ -z "$mprops" ] || printf '%s\n' "$mprops" | grep -Fq '"Online" b false'; then
                offline_ok=1
            fi
            if [ -z "$iprops" ] || printf '%s\n' "$iprops" | grep -Fq '"Registered" b false'; then
                ims_off=1
            fi

            if [ "$offline_ok" -eq 1 ] && [ "$ims_off" -eq 1 ]; then
                if [ "$graceful_complete" -eq 1 ] || [ "$graceful_failed" -eq 1 ]; then
                    break
                fi
                if [ "$graceful_seen" -eq 0 ] && [ "$require_teardown" -eq 0 ]; then
                    break
                fi
            fi
            sleep 0.1
            i=$((i + 1))
        done

        if [ "$graceful_failed" -eq 1 ]; then
            echo "Graceful IMS teardown failed; aborting restart and restoring Online=$orig_online." >&2
            restore_online "$orig_online" || true
            exit 1
        fi
        if [ "$graceful_seen" -eq 1 ] && [ "$graceful_complete" -ne 1 ]; then
            echo "Graceful IMS teardown timed out; aborting restart and restoring Online=$orig_online." >&2
            restore_online "$orig_online" || true
            exit 1
        fi
        if [ "$require_teardown" -eq 1 ] && [ "$ims_was_reg" -eq 1 ] && [ "$graceful_complete" -ne 1 ]; then
            echo "Required graceful IMS teardown did not complete; aborting restart and restoring Online=$orig_online." >&2
            restore_online "$orig_online" || true
            exit 1
        fi
        if [ "$graceful_complete" -eq 1 ]; then
            echo "Graceful IMS pre-offline teardown verified complete (pid=$running_pid)."
        elif [ "$graceful_seen" -eq 0 ] && [ "$ims_was_reg" -eq 1 ]; then
            echo "Note: running plugin did not log graceful IMS teardown; if the first post-upgrade call stalls, toggle airplane mode ON/OFF once." >&2
        fi
    fi
fi

systemctl daemon-reload
if ! systemctl restart ofono; then
    echo "ofono.service restart failed; attempting to restore $modem_path Online=$orig_online." >&2
    if [ "$orig_online" = "true" ] || [ "$orig_online" = "false" ]; then
        restore_online "$orig_online" || true
    fi
    exit 1
fi

if [ "$orig_online" = "true" ] || [ "$orig_online" = "false" ]; then
    restore_online "$orig_online" || true
fi
