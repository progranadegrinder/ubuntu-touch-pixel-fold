# VoLTE on the Pixel Fold: talking to the Shannon IMS stack

Research notes, 2026-12-13 to 2026-12-15. Status: **test calls over VoLTE work
in both directions with voice, driven by a script.** oFono does not know about
IMS yet, so this is not usable for daily calls.

Tested only on one Pixel Fold (Tensor G2, Exynos 5300 modem) with one carrier
(MEO, Portugal). Other Tensor Pixels use the same family of Samsung modem
software, so the method may carry over; this is not tested.

## How it fits together

- The modem runs the whole IMS stack itself: SIP, security, RTP and codecs.
  Linux never sees the SIP or voice packets.
- On Android the system app ShannonIms controls it through a vendor HIDL
  service that is also up under Halium:
  `vendor.samsung_slsi.telephony.hardware.radioExternal@1.0::IOemSlsiRadioExternal/rilExternal`.
- Messages are a numeric id plus a little-endian payload. The layouts were
  worked out by reading the decompiled app.
- Tools: [felix-ims-probe](../tools/felix-ims-probe) (libgbinder client and test
  script) and [ofono-binder-build](../tools/ofono-binder-build) (patch needed to
  bring up the IMS data connection).

## Registration

1. oFono activates the `ims` context. Without the plugin patch the modem answers
   2253 (`MATCH_ALL_RULE_NOT_ALLOWED`).
2. `45` SET_VOICE_OPERATION, mode 1.
3. `137` AIMS_STACK_START: SIM ready, stack type = slot + 1.
4. `104` HIDDEN_MENU in two parts: SIP timers, device names and User-Agent, then
   media settings. The app always sends it before the first registration.
5. `105` AIMS_ADD_PDN_INFO: address and P-CSCF list of the IMS connection, plus
   the offering type.
6. The modem registers and reports `3012` AIMS_REGISTRATION, state 2.
7. `48` SET_IMS_REGISTRATION_STATE: registered, 1 = cellular.

**What made the difference.** The first attempts failed at once with status 5
(register fail). Two things were missing and were added together, so it is not
known which one was decisive:

- the offering type needs the access bit: voice 1 + SMS 2 + cellular 32 = **35**;
- the hidden menu messages (step 4).

## Calls

| Step | Message |
|---|---|
| Incoming call | `3010` AIMS_CALL_RING: type, call id, number |
| Answer | `101`: call type 1, media direction 1 (send + receive), video port 0 |
| Dial | `100`: call type 1, CLIR, number, the rest 0 for a normal call |
| State changes | `3011` AIMS_CALL_STATUS: 0 active, 2 dialing, 3 alerting, 6 released |
| Hang up | `102`: call id, 1, reason 0 |
| Codec and RTP statistics | `3066` and `3051` |

## Audio

The same path as a normal call. Switching the PulseAudio card
`droid_card.primary` to the profile `voicecall` and selecting the output port is
enough; the modem and the audio DSP do the rest. The ringback tone is heard too.

## Results (2026-12-15)

| Test | Result |
|---|---|
| Registration | ✅ every run since the fix |
| Incoming call, answered for 40 s | ✅ voice both ways, 1325 packets sent, 1221 received, 0 lost |
| Outgoing call, 30 s | ✅ ringback, caller ID shown, voice both ways |
| Codec | narrowband, 12.2 kbit/s (HD voice not looked into yet) |

## Still to do

- Native oFono extension: an opt-in `ofono-binder-plugin` `felix-ims` extension
  integrating this mechanism into oFono and the Lomiri Dialer (including
  cold-boot registration and airplane-mode/restart recovery) is now available in
  [docs/16-native-volte-ofono.md](16-native-volte-ofono.md) and
  [tools/ofono-binder-build](../tools/ofono-binder-build/) (upstream PR:
  [mer-hybris/ofono-binder-plugin#107](https://github.com/mer-hybris/ofono-binder-plugin/pull/107)).
- Emergency calls: check how they are handled before enabling IMS by default.
- Handover to 2G during a call, SMS while registered, loss and recovery of
  coverage, call waiting, battery use.
- Wideband codecs; earpiece and Bluetooth during a VoLTE call.
