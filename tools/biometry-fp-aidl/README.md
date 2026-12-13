# libbiometry_fp_api for AIDL fingerprint HALs (felix)

biometryd, the Ubuntu Touch biometrics daemon, loads `libbiometry_fp_api.so`
through libhybris and calls the `u_hardware_biometry_*` C API
(`include/biometry/hardware/biometry.h`, copied from biometryd 0.3.1). The
upstream library (`android/hybris/biometry_fp_hidl_for_hybris.cpp` in
biometryd) only speaks the HIDL `IBiometricsFingerprint@2.1` HAL. The Pixel
Fold, like most Android 12+ devices, only has the AIDL HAL
`android.hardware.biometrics.fingerprint.IFingerprint/default`, so biometryd
fails with `dlopen libbiometry_fp_api.so not found`.

`biometry_fp_aidl_for_hybris.cpp` implements the same C API on top of the AIDL
HAL:

| C API | AIDL |
|---|---|
| `new` | `IFingerprint/default`, `getSensorProps` → sensor id (waits up to 60 s for the HAL) |
| `setNotify` / `setActiveGroup(gid)` | `createSession(sensorId, gid, ISessionCallback)` |
| `preEnroll` | `ISession.generateChallenge` (answer from `onChallengeGenerated`) |
| `enroll(gid, timeout, uid)` | new challenge → `IGatekeeper/default` enroll + verify of a fixed password (same approach as upstream) → `HardwareAuthToken` → `ISession.enroll` |
| `authenticate(opId, gid)` | `ISession.authenticate` |
| `enumerate` / `remove(gid, fid)` | `enumerateEnrollments` / `removeEnrollments` (fid 0 = all) |
| `cancel` | the operation's `ICancellationSignal` |
| `getAuthenticatorId` | `ISession.getAuthenticatorId` (answer from the callback) |

Callbacks are mapped back to the HIDL-style ones (`onAuthenticationFailed` →
authenticated with finger id 0, lockout → `ERROR_LOCKOUT`).

On felix the HAL only works after `felix-shared-secret` (TEE auth-token key)
and `felix-fingerprint-hal` (google-felix overlay) have run at boot.

## Build
In the waydroid-a16 Android tree (as for `tools/shared-secret`):
```
cp -r tools/biometry-fp-aidl <tree>/src/vendor/felix-biometry-fp-aidl
./build.sh shell
source build/envsetup.sh; lunch lineage_waydroid_arm64-bp4a-userdebug
m libbiometry_fp_api
```
The AIDL interface libraries are linked statically; if the tree has other
versions than the ones in `Android.bp`, adjust the `-Vn` suffixes.

License: LGPL-3.0 (derived from biometryd).
