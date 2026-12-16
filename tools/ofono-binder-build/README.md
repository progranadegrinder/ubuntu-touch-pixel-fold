# ofono-binder-plugin build (felix)

Rebuilds `ofono-binder-plugin` for arm64 from upstream git (mer-hybris) at the
version installed on the phone (1.1.33; UBports ships 1.1.33-0ubports1 and
repo.ubports.com has no source packages), with the patches in `patches/`, and
copies `binderplugin.so` to `out/`. Build dependencies come from
repo.ubports.com 24.04-2.x.

## Patches
- `0001-felix-aidl-setupdatacall-ims-profile-id-and-dnn.patch` — for the IMS
  data profile only, send `profileId` = IMS (2) and the APN as the traffic
  descriptor DNN in the AIDL `setupDataCall`, like Android's DataProfile. The
  Samsung SIT RIL on felix rejected the IMS PDN with data call status 2253
  (`MATCH_ALL_RULE_NOT_ALLOWED`). Environment switches for ofono:
  `OFONO_BINDER_LEGACY_PROFILE=1` (old behaviour), `OFONO_BINDER_MATCH_ALL=1`
  (`matchAllRuleAllowed` for IMS).
- `0002-felix-no-indications-with-the-display-off.patch` — with the display off,
  send an empty indication filter. Upstream 1.1.33 always asks for all
  indications, so the modem sent its signal strength once per LTE paging cycle
  (1.28 s) and woke the phone about 47 times a minute. Measured on the phone with
  the patch: below 1 a minute, with VoLTE registered.
- `0003-felix-match-all-rule-for-the-internet-pdn.patch` — backport of upstream
  `0aa8511` (1.1.39): set `matchAllRuleAllowed` for the internet PDN too. Without
  it the modem could reject the internet PDN with 2253 when the phone tried to
  bring mobile data back after the network dropped it.

The patches are applied when the source is cloned; apply a new one by hand to an
existing `src-*` folder.

```
./build.sh            # or ./build.sh <upstream tag>
```
