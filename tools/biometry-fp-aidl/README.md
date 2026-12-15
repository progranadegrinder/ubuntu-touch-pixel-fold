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
| `new` | returns at once; a background thread waits for `IFingerprint/default` and reads the sensor id with `getSensorProps` |
| `setNotify` | stores the callbacks (the session is opened by the first request) |
| `setActiveGroup(gid)` | `createSession(sensorId, gid, ISessionCallback)` |
| `preEnroll` | `ISession.generateChallenge` (answer from `onChallengeGenerated`) |
| `enroll(gid, timeout, uid)` | new challenge → `IGatekeeper/default` enroll + verify of a fixed password (same approach as upstream) → `HardwareAuthToken` → `ISession.enroll` |
| `authenticate(opId, gid)` | `ISession.authenticate` |
| `enumerate` / `remove(gid, fid)` | `enumerateEnrollments` / `removeEnrollments` (fid 0 = all) |
| `cancel` | the operation's `ICancellationSignal` |
| `getAuthenticatorId` | `ISession.getAuthenticatorId` (answer from the callback) |

Callbacks are mapped back to the HIDL-style ones (`onAuthenticationFailed` →
authenticated with finger id 0, lockout → `ERROR_LOCKOUT`).

`new` must not block: biometryd only registers `com.ubports.biometryd.Service`
on D-Bus after it returns, and Lomiri checks `Biometryd.available` once, when
the greeter starts. The felix HAL comes up about 30 s after boot, so a blocking
`new` made Lomiri see biometryd as unavailable and the lockscreen never asked
for a finger.

`authenticate` before the HAL is ready waits for it and does not fail: Lomiri
counts every failure as a wrong finger, redraws the passcode prompt and gives
up after five. If the HAL dies, the bridge looks for it again and sends the
waiting request to the new one. Other requests wait up to 2 s and then fail.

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

## Install
The google-felix overlay ships the built library and a systemd drop-in:
```
/usr/lib/aarch64-linux-gnu/felix-hybris/libbiometry_fp_api.so
/etc/systemd/system/biometryd.service.d/felix-hybris.conf
  Environment=HYBRIS_LD_LIBRARY_PATH=/usr/lib/aarch64-linux-gnu/felix-hybris:/system/lib64:/odm/lib64:/vendor/lib64
```
Setting `HYBRIS_LD_LIBRARY_PATH` replaces the libhybris default
(`/system/lib64:/odm/lib64:/vendor/lib64`), so the default is repeated after
our folder. The root filesystem is read-only, hence a folder under `/usr/lib`
installed by the image.

## Use
Set a passcode or passphrase in System Settings → Security & Privacy → Lock
phone, enrol in Biometrics and turn "Fingerprint" on. The felix sensor is in
the power button: wake the screen, then rest the finger on the button without
pressing it.

License: LGPL-3.0 (derived from biometryd).
