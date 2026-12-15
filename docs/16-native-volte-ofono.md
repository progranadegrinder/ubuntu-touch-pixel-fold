# Native VoLTE in oFono and the Lomiri Dialer (`felix-ims`)

Builds on the Samsung Shannon IMS (`IOemSlsiRadioExternal`) mechanism documented
in [docs/15-volte-shannon-ims.md](15-volte-shannon-ims.md) by integrating IMS
registration, voice calling, and airplane-mode/restart lifecycle recovery
directly into `ofono-binder-plugin` (`1.1.33`) as an opt-in `BinderExtPlugin`
(`felix-ims`).

- **Upstream PR** (rebased on `mer-hybris/ofono-binder-plugin` `master` / `1.1.44`):
  [mer-hybris/ofono-binder-plugin#107](https://github.com/mer-hybris/ofono-binder-plugin/pull/107)
- **Build, patches, and install/rollback scripts**:
  [tools/ofono-binder-build](../tools/ofono-binder-build/)

## Compatibility with `tools/felix-ims-probe`

Both `felix-ims` and `tools/felix-ims-probe/felix-ims-register.py` control the
same vendor HIDL service
(`vendor.samsung_slsi.telephony.hardware.radioExternal@1.0::IOemSlsiRadioExternal/rilExternal`)
and use the same two `104:` hidden-menu records and `105` offering `35`.
Do **not** run `felix-ims-register.py` while `felix-ims` is active in `ofonod`,
as both register callbacks on the same modem IMS stack.

## Architecture Summary

1. **Opt-in activation**: Only loads when a slot explicitly sets
   `extPlugin = felix-ims:config=/path/to/ims-104-config.txt` in
   `/etc/ofono/binder.d/felix.conf`.
2. **Registration sequence**: Activates the `ims` APN (`context3`), runs
   `136 (DEL_PDN) -> 138 (STACK_STOP) -> 48(0) -> 45 -> 137 (STACK_START) -> 104[0] -> 104[1] -> 105 (dynamic PDN)`,
   waits for `3012 state=2`, sends registration feedback `48(1,1)`, and advertises
   oFono `Registered=true` / `VoiceCapable=true` only after `response 48` confirms
   transport is idle.
3. **Native dialer integration**:
   - Defers `request 100` dial completion until `3011` reports the real IMS call
     (`id = 256 + cp_id`), preventing oFono core from synthesizing a duplicate
     `/ril_X/voicecall01`.
   - De-duplicates RIL shadow calls (`felix_call_shadow.c`), filters autodropped
     `3010` rings (`mCallReleaseCause != 0`), and logs numeric-only `mStateReason`,
     `mEndCause`, and `mSipErrorCode`.
4. **Airplane-mode & service-restart recovery**:
   - Coordinates shared-baseband offline transitions across `/ril_0` and `/ril_1`
     so `103 (SIP REGISTER Expires: 0) -> 3012(1) -> 136 -> 138 -> 48(0)` completes
     before RF powers down (eliminating T-Mobile stale-contact `SIP 487` failures).
   - Guards ordinary non-emergency CS RIL fallback while IMS is registering or
     busy, preventing CSFB attempts from triggering `TERMINATED_CSFB_REQ`
     (`end_cause=128`).
   - `scripts/graceful-ofono-restart.sh` performs cursor-scoped verified pre-offline
     deregistration before restarting `ofono.service` and refuses to interrupt
     active calls unless `--force` is passed.

## Physical SIM (`/ril_0`) vs eSIM (`/ril_1`) Slot Configuration

- **eSIM (slot 1 / `/ril_1`)**: Physically verified configuration. The installer
  defaults to `--modem /ril_1` and writes `extPlugin = felix-ims:config=...`
  under `[ril_1]`.
- **Physical SIM (slot 0 / `/ril_0`)**: `scripts/install-persistent-volte.sh`,
  `scripts/graceful-ofono-restart.sh`, and `scripts/rollback-persistent-volte.sh`
  all accept `--modem /ril_0`. Note that in `binder_felix_ims.c`, `FELIX_SLOT`
  (1) and `FELIX_CONTEXT_PATH` (`"/ril_1/context3"`) currently default to slot 1;
  physical SIM testing on slot 0 requires setting `FELIX_SLOT 0` (with
  `137` stack type `1` and `/ril_0/context3`) and has not yet been physically
  verified with this build.

## Physical Testing Results (T-Mobile US, Pixel Fold / `felix`, Ubuntu Touch 24.04-2.x)

Tested on `1.1.33`-based build `8e1fefc3` (eSIM `/ril_1`, T-Mobile US LTE):

| Test | Result |
|---|---|
| Persistent cold-boot IMS auto-registration | ✅ `Registered=true`, `VoiceCapable=true` automatically after reboot |
| Outgoing voicemail & external phone calls | ✅ Two-way audio, clean hangup (`end_cause=16`), zero duplicate/stale calls |
| Rapid airplane-mode ON/OFF cycling | ✅ Clean `103 -> 3012(1) -> 136 -> 138 -> 48(0)` teardown and immediate re-registration/calling |
| Premature dial during registration / rapid redial | ✅ Ordinary CS RIL fallback blocked cleanly; redial succeeds over IMS |
| Mobile-data-disabled airplane-mode recovery | ✅ IMS context reactivates even with internet data disabled |
| Graceful `ofono` restarts (`graceful-ofono-restart.sh`) | ✅ Verified deregistration before restart; immediate outgoing calls without airplane-mode toggle |
| Consecutive incoming calls (on `8e1fefc3`) | 🟡 Initial incoming call verified on earlier checkpoint; consecutive incoming calls on `8e1fefc3` pending final second-phone test |

## Emergency Calling & Known Limitations

- **⚠️ Emergency calling (`911`, `112`, etc.)**: `felix-ims` intentionally
  declines emergency numbers and bypasses the CS fallback guard for them so
  oFono's native cellular emergency path handles them. **Emergency calling over
  VoLTE has NOT been physically tested and must not be assumed working.** Do not
  enable IMS by default on images without verifying emergency call routing on
  your carrier.
- **No proprietary blobs distributed**: Users must extract the two `104:` media
  configuration records from their own device's stock `ShannonIms.apk`.
- **Upstream `ofonod` exit `SIGSEGV`**: On `systemctl stop/restart ofono`,
  upstream `ofonod` / `ofono-binder-plugin` may log a benign `g_object_unref`
  exit `SIGSEGV` (`status=11/SEGV`). Because `graceful-ofono-restart.sh` completes
  IMS deregistration *before* `SIGTERM`, this does not affect calling or restart
  reliability.
