# ofono-binder-plugin build (felix)

Rebuilds `ofono-binder-plugin` for arm64 from upstream git (mer-hybris) at the
version installed on the phone (`1.1.33`; UBports ships `1.1.33-0ubports1` and
`repo.ubports.com` has no source packages), with the patches in `patches/`, and
copies `binderplugin.so` to `out/`. Build dependencies come from
`repo.ubports.com` 24.04-2.x.

Upstream PR (rebased on `1.1.44` / `master`):
[mer-hybris/ofono-binder-plugin#107](https://github.com/mer-hybris/ofono-binder-plugin/pull/107)

## Patches

1. `0001-felix-aidl-setupdatacall-ims-profile-id-and-dnn.patch` — for the IMS
   data profile only, send `profileId` = IMS (2) and the APN as the traffic
   descriptor DNN in the AIDL `setupDataCall`, like Android's `DataProfile`. The
   Samsung SIT RIL on `felix` rejected the IMS PDN with data call status 2253
   (`MATCH_ALL_RULE_NOT_ALLOWED`). Environment switches for oFono:
   `OFONO_BINDER_LEGACY_PROFILE=1` (old behaviour), `OFONO_BINDER_MATCH_ALL=1`
   (`matchAllRuleAllowed` for IMS).
2. `0002-felix-ims-native-volte-extension.patch` — opt-in `felix-ims`
   `BinderExtPlugin` (`BinderExtIms` + `BinderExtCall`) implementing native
   oFono/Dialer VoLTE over Samsung `IOemSlsiRadioExternal`:
   - Activates **only** when explicitly configured via
     `extPlugin = felix-ims:config=/path/to/ims-104-config.txt`.
   - Automatic IMS PDN activation, dynamic request `105` generation from live
     IPv6/IPv4 bearer metadata, `48(1,1)` registration feedback gating
     `Registered=true`, deferred dial completion (no duplicate calls), RIL
     call-shadow de-duplication, and `3010` autodrop filtering.
   - Reliable airplane-mode and service-restart recovery via shared-baseband
     graceful pre-offline teardown (`103 -> [3012] -> 136 -> 138 -> 48(0)`),
     ordinary non-emergency CS RIL fallback guard (preserving `911`/`112` and
     shortcodes), 15s post-`105` self-heal watchdog, and LIFO `ext_slot` shutdown.
   - Includes host protocol tests (`tests/test_felix_ims_protocol.c`), call-shadow
     tests (`tests/test_felix_call_shadow.c`), and the 11-scenario
     production-callback integration harness (`tests/test_felix_ims_integration.c`).

## Build & Test

```sh
./build.sh            # builds 1.1.33 with patches/ -> out/binderplugin.so
```

Run the host protocol regression tests after `./build.sh`:
```sh
cc -std=c11 -Wall -Wextra -Werror -pedantic -Isrc-1.1.33/src \
    src-1.1.33/src/felix_ims_protocol.c src-1.1.33/tests/test_felix_ims_protocol.c \
    -o /tmp/test_felix_ims_protocol && /tmp/test_felix_ims_protocol
```

## Configuration & Reversible Persistent Installation

1. Extract the two `104:` hidden-menu media-config records (151 bytes and 879
   bytes; no subscriber identifiers) from your own stock firmware's
   `ShannonIms.apk` (see [docs/15-volte-shannon-ims.md](../../docs/15-volte-shannon-ims.md)
   and [docs/16-native-volte-ofono.md](../../docs/16-native-volte-ofono.md)) into
   a two-line file (`104:<302-hex>` and `104:<1758-hex>`).
2. Install persistently without touching the rootfs (service-private systemd
   drop-in under `/etc/systemd/system/ofono.service.d/50-felix-volte.conf`):
   ```sh
   sudo scripts/install-persistent-volte.sh \
       --plugin out/binderplugin.so \
       --config /path/to/ims-104-config.txt \
       --modem /ril_1   # eSIM (slot 1); see docs/16 for physical SIM (/ril_0) notes
   ```
3. Restart `ofono` safely at any time with graceful IMS deregistration:
   ```sh
   sudo /userdata/felix-overrides/volte/graceful-ofono-restart.sh --modem /ril_1
   ```
4. Roll back to the previous override or stock `ofono`:
   ```sh
   sudo scripts/rollback-persistent-volte.sh --to-stock
   ```
