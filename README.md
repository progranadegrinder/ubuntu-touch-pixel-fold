# Ubuntu Touch for Google Pixel Fold (felix)

> **Status:** 🟢 Phase 4 — **Ubuntu Touch 24.04 follows the fold:** Lomiri moves between the inner and the cover panel live when the phone is opened or closed, with audio, calls, SMS and LTE mobile data, on Halium 16 / Android 16 / kernel 6.1, with SSH over USB. First public image available — see [Downloads](#downloads).

An effort to bring [Ubuntu Touch](https://ubuntu-touch.io) to the **Google Pixel Fold (1st gen, 2023)** — aiming to be the first daily-usable Ubuntu Touch port on a foldable phone, including proper cover/inner display switching and a tablet-style experience on the unfolded screen.

Maintainer: **Sandro Rei** ([@sandrrei](https://github.com/sandrrei))

> **Note:** This port is developed with the help of an AI assistant (Claude).
> All changes are tested by me on my own Pixel Fold before they are published.

[![Donate using Liberapay](https://liberapay.com/assets/widgets/donate.svg)](https://liberapay.com/sandrrei/donate)

---

## Downloads

**Public image — build 2026-12-06.** Unofficial, work in progress — flash at your own risk.

> Build 2026-12-06: Waydroid sound (a radio, a podcast) keeps playing with the
> screen off, and Waydroid is now an optional install (see below).

> Build 2026-12-04 did not boot on a clean install. Wrong permissions on system
> directories stopped Lomiri from starting, fold switching was disabled, and the
> flash steps erased `userdata` in fastbootd, where it fails. Build 2026-12-05 fixes
> all three and was tested with a clean install on my own Pixel Fold. If you
> downloaded 2026-12-04, download again.
>
> eSIM: install USim from the OpenStore. After you switch a profile on or off in
> USim, restart oFono so the modem picks up the change. Run this in a terminal or
> over SSH (it asks for your passcode):
>
> ```sh
> sudo systemctl restart ofono
> ```
>
> The mobile network appears after a few seconds. If a profile shows as enabled but
> there is still no network, switch it off and on again in USim, then restart oFono.

➡️ **https://nextcloud.srei.duckdns.org/s/tHwJNt5PYBr5JoT**

The share holds the boot images, `rootfs.img`, the device tarball, `FLASH.md` (flashing steps) and `SHA256SUMS`. Verify your download before flashing:

```sh
sha256sum -c SHA256SUMS
```

### Waydroid (optional)

> **New, not yet tested on a clean install.** Report problems in the XDA thread.

The Ubuntu Touch image does not include the Android images for Waydroid. Install
them only if you want Android apps. On the phone, in a terminal or over SSH:

```sh
felix-waydroid-setup
```

It downloads `system.img` and `vendor.img` (about 1.5 GB) from the `waydroid/`
folder of the share, checks them against `SHA256SUMS`, puts them in
`~/waydroid-images` and runs `waydroid init`. It asks for your passcode. To use
images you already copied to the phone, pass their folder:
`felix-waydroid-setup ~/Downloads/waydroid`.

The images are LineageOS 23.2 for Waydroid (Android 16), built with this port's
patches (host GPU, camera provider; see [tools/waydroid-a16](tools/waydroid-a16/)).
They contain **no Google apps**: Google Play and Play services are not
redistributable. If you want them, adding them is your own choice and
responsibility.

Trouble downloading or flashing? Post in the [XDA thread](https://xdaforums.com/t/wip-os-ubuntu-touch-24-04-waydroid-android-16-for-google-pixel-fold-felix-built-with-ai-assistance.4811353/) or open a [GitHub issue](https://github.com/sandrrei/ubuntu-touch-pixel-fold/issues).

## Installation

> **Before you start — which Android?** Any recent Android is fine; updating to the latest
> Android 17 by normal system update first matches the tested setup. The install keeps the
> stock **Android 17 bootloader and baseband** and flashes only an **Android 16 base**
> (vendor and system partitions, *without* `bootloader`/`radio`) for Halium 16.
> Tested on bootloader `felix-17.0-16466937` with vendor `felix:16/CP1A.260505.005`.
> Buying one? Check that **OEM unlocking** can be enabled (carrier units such as Verizon
> can never be unlocked); the bootloader screen should say *Device state: locked (unlockable)*.

Flash the prebuilt image above, or build it yourself. Pick the path for what the phone runs now:

- **Coming from stock Android or another OS** — a fresh install that **erases the phone**: follow [docs/11-install-from-android.md](docs/11-install-from-android.md). It walks through unlocking, the backup, the bootloader-free Android 16 base, building and flashing.
- **Already running this port** — apply an update **without wiping**: follow [docs/10-updating-a-running-device.md](docs/10-updating-a-running-device.md).

> ⚠️ This device has **anti-rollback = 2**: never flash `bootloader`, `radio`, or an older `bootloader-felix-*.img`, and never run a factory `flash-all.sh` that includes them. Keep the stock Android 17 bootloader and baseband. Full safety rules in [docs/11](docs/11-install-from-android.md#-the-hard-safety-rules).

Back up your apps and settings so you can return to this exact state: [docs/12-backup-restore.md](docs/12-backup-restore.md).

## Why the Pixel Fold?

- **Unlockable bootloader** on non-carrier units, with official [LineageOS support](https://wiki.lineageos.org/devices/felix/) — a solid source for kernel and device trees.
- **Google Tensor G2 (GS201)** — the same SoC as the Pixel 7 / 7 Pro, so kernel and driver work can be shared with other Tensor ports.
- **Two displays** (5.8" cover, 7.6" inner) — a natural fit for Lomiri's convergence model: phone layout when folded, tablet layout when unfolded.
- No foldable currently has a usable Ubuntu Touch port.

## Device

| | |
|---|---|
| Device | Google Pixel Fold (2023) |
| Codename | `felix` |
| SoC | Google Tensor G2 (GS201) |
| RAM | 12 GB LPDDR5 |
| Displays | 5.8" 1080×2092 OLED (cover), 7.6" 2208×1840 foldable OLED (inner) |
| Launch Android | 13 |
| SIM | Nano SIM + eSIM |

> ⚠️ Carrier-locked units (e.g. Verizon) usually have a permanently locked bootloader. Make sure **OEM unlocking** can be enabled before buying.

---

## Roadmap

### Phase 0 — Preparation
- [x] Contact the UBports porting community → [forum topic](https://forums.ubports.com/topic/12812/porting-google-pixel-fold-felix-halium-14-on-an-android-14-qpr3-vendor-without-vndk) (no other Tensor GS201 port found)
- [x] Decide the Halium version to target → **Halium 14 on Android 14 vendor** (see [docs/02-android-halium-base.md](docs/02-android-halium-base.md))
- [ ] Set up the build host (Ubuntu, ~300 GB free disk, plenty of RAM)
- [ ] Create the repositories (device tree, kernel, build scripts) and CI

### Phase 1 — Base device
- [x] Unlock the bootloader
- [ ] Install LineageOS (`felix`) to validate hardware
- [x] Pick the Android base version → Android 14 (last felix A14 factory image)
- [x] Full backup of all partitions + device info snapshot (procedure: [docs/03-backup-procedure.md](docs/03-backup-procedure.md), scripts in [scripts/](scripts/))
- [x] Re-capture `fastboot getvar all` in unlocked state ([docs/logs/02-fastboot-getvar-unlocked.txt](docs/logs/02-fastboot-getvar-unlocked.txt): only `unlocked:yes` changed; bootloader, baseband and anti-rollback counters unchanged)
- [x] **Go/no-go:** flash Android 14 factory image *without* `bootloader`/`radio` and confirm it boots on the Android 17 bootloader ✅
- [x] **Moved to Halium 16 / Android 16 / kernel 6.1** (following UBports' Pixel 9 port); the Android 14 steps above are history — current install: [docs/11](docs/11-install-from-android.md)
- [x] Collect `dmesg`, partition layout and vendor blob list → analysis in [docs/04-device-analysis.md](docs/04-device-analysis.md)

### Phase 2 — First boot
- [x] Build the Halium-patched kernel (UBports `android14-6.1-halium` + GS201/felix trees)
- [x] Build the boot images and the Halium 16 system image ([google-felix](https://github.com/sandrrei/google-felix))
- [x] Boot the Ubuntu Touch rootfs
- [x] **Milestone:** SSH over USB into Ubuntu Touch ✅

### Phase 3 — Graphical session
- [x] Lomiri running (both panels detected)
- [x] Normal phone/tablet shell with on-screen keyboard (patched qtmir, one panel at a time)
- [x] Touch input (inner panel needs a calibration matrix, done)
- [x] Wi-Fi (connects; installing an app from the OpenStore works)
- [x] Audio (speaker, microphone, volume keys)
- [ ] **Milestone:** first public demo video

### Phase 4 — Foldable support (core goal)
- [x] Read the fold state (Hall sensor, `/sys/devices/platform/hall_sensor/state`)
- [x] Pick the cover or inner display from the fold state at session start (qtmir patch)
- [x] Switch between cover and inner display live on fold/unfold
- [ ] Tablet / convergence layout on the inner display
- [x] Correct orientation on both panels
- [ ] Correct scaling (grid units) per display
- [ ] **Milestone:** seamless fold/unfold demo

### Phase 5 — Daily driver & release
- [x] Cellular: calls, SMS, mobile data (LTE)
- [ ] VoLTE (in progress: standalone script works both ways with voice, [docs/15](docs/15-volte-shannon-ims.md); opt-in native oFono/Dialer integration verified on T-Mobile US for outgoing calls, cold boot, and airplane-mode recovery, [docs/16](docs/16-native-volte-ofono.md) — emergency calls and full carrier coverage still to verify)
- [x] eSIM: download and enable profiles with the USim app (the eSIM is mapped to slot 2 at boot, [felix-simslots](tools/simslots/))
- [x] Cameras (rear and front, on both panels)
- [x] Deep sleep in standby (battery about 1.7 %/h idle, no SIM)
- [x] GPS (also for Android apps in Waydroid)
- [x] Fingerprint (enrolment in System Settings and lockscreen unlock, via the AIDL bridge `tools/biometry-fp-aidl`)
- [x] Waydroid with Android 16 (own build, Mali GPU acceleration, GPS, camera, sleep with the screen off)
- [ ] UBports Installer support and OTA updates
- [ ] Submit the device to [devices.ubuntu-touch.io](https://devices.ubuntu-touch.io)

---

## Hardware support matrix

| Feature | Status |
|---|---|
| Boot | ✅ |
| SSH over USB | ✅ |
| Display (cover) | ✅ (used when closed) |
| Display (inner) | ✅ (used when open) |
| Fold/unfold switching | ✅ (live, session kept) |
| Touch | ✅ (both panels) |
| Wi-Fi | ✅ (connects; OpenStore app install works) |
| Bluetooth | ✅ (pairing; clean A2DP audio to a speaker/headset, also from Waydroid; calls over Bluetooth not tested) |
| Audio | ✅ (speaker, microphone, volume keys, in-call earpiece, headset jack) |
| Calls / SMS | ✅ (calls in and out, earpiece and microphone; SMS received) |
| VoLTE | 🟡 (in progress: standalone script works both ways with voice, [docs/15](docs/15-volte-shannon-ims.md); opt-in native oFono/Dialer `felix-ims` extension in [tools/ofono-binder-build](tools/ofono-binder-build/) verified on T-Mobile US for cold-boot registration, outgoing calls, and airplane-mode recovery — [docs/16](docs/16-native-volte-ofono.md); emergency calls not yet tested) |
| Mobile data | ✅ (LTE) |
| eSIM | ✅ (profiles download, install and enable with the USim app; the eSIM registers as SIM 2 next to the SIM tray and receives SMS) |
| Cameras | ✅ (rear and front on both panels: preview, photos upright in every position) |
| GPS | ✅ (location service; Android apps in Waydroid get the position too) |
| Fingerprint | ✅ (side power-button sensor: enrol in System Settings → Security & Privacy → Biometrics, unlock from the lockscreen. The FPC service starts on every boot after `felix-shared-secret` sets up the TEE key that Halium never agreed; biometryd talks to the AIDL fingerprint HAL through [`tools/biometry-fp-aidl`](tools/biometry-fp-aidl), a new `libbiometry_fp_api.so` (upstream only supports the HIDL HAL). Needs a passcode; wake the screen, then rest the finger on the button without pressing) |
| Waydroid | 🟡 (Android 16: Mali GPU acceleration, display, Play Store, sound, keyboard, rotation, fold/unfold, GPS, sleep with the screen off, chat notifications kept in the messaging menu; camera; public image without Google apps and how to add them: [docs/14](docs/14-waydroid-public-image.md); optional Magisk for apps that check for root, see [docs/09](docs/09-waydroid-magisk.md); apps that need a Play Integrity verdict do not work, see [docs/09](docs/09-waydroid-magisk.md#apps-that-need-a-play-integrity-verdict--not-possible-in-waydroid)) |

Legend: ✅ working · 🟡 partial · ❌ not working / not tested

---

## Progress log

### 2026-11-27 — Device acquired, stock firmware recorded

Test unit: Pixel Fold G9FPL, 256 GB, bootloader still locked, OEM unlocking available.

| Property | Value |
|---|---|
| `ro.product.device` | `felix` |
| `ro.build.version.release` | 17 |
| `ro.build.id` | `CP4A.261105.040.A1` |
| `ro.build.version.security_patch` | 2026-11-05 |
| `ro.boot.flash.locked` | 1 (locked) |
| `ro.boot.hardware.revision` | MP1.0 |

![Stock device info via adb](docs/images/01-stock-device-info.png)

Bootloader (`fastboot getvar all`, full log in [docs/logs/01-fastboot-getvar-stock.txt](docs/logs/01-fastboot-getvar-stock.txt), serials redacted):

| Variable | Value |
|---|---|
| `version-bootloader` | `felix-17.0-16466937` |
| `version-baseband` | `g5300q-260818-261007-B-16536936` |
| `ap-ar-ns` / `ap-ar-s` | 2 / 2 (anti-rollback counters) |
| `gsa-fw-ar` | 2 |
| `unlocked` | no |
| `current-slot` | a |
| Storage | 256 GB UFS 3.1 (Kioxia) |
| RAM | 12 GB LPDDR5 (Micron) |

Fastboot screen confirms **Device state: locked (unlockable)**:

![Fastboot mode, locked (unlockable)](docs/images/02-fastboot-locked-unlockable.jpg)

**Open question:** the device ships Android 17, while the newest Halium release targets an older Android version. Anti-rollback status for felix must be confirmed before any downgrade is attempted.

---

### 2026-11-27 — Bootloader unlocked

```console
$ fastboot flashing unlock
OKAY [  0.041s]
$ fastboot getvar unlocked
unlocked: yes
```

![Fastboot mode, unlocked](docs/images/03-fastboot-unlocked.jpg)

Stock Android 17 firmware kept on the device for now. Next: decide the Android/Halium base and test whether felix can be downgraded.

---

### 2026-11-27 — Android / Halium base decided

> **Superseded:** the port later moved to Halium 16 on an Android 16 base (kernel 6.1). This section is kept as history.

**Decision:** target **Halium 14**, running on the vendor side of the **last Android 14 felix factory image**, with the device tree and kernel taken from **LineageOS 21** (Android 14).

- Halium 14 is the newest Halium supported by UBports; it maps to VNDK 34 (Android 14). Android 15+ dropped VNDK, so the stock Android 17 vendor cannot be used.
- The kernel will be **5.10** (Android 14 era). Felix moved to 6.1 only with Android 15 QPR2 (March 2025); a 6.1 move can be evaluated later.
- **Anti-rollback:** `ap-ar-ns`/`ap-ar-s`/`gsa-fw-ar` = 2. The Android 17 bootloader and radio are kept — **never flash an older `bootloader-felix-*.img`**.

Open risk: it is not yet confirmed that the Android 17 bootloader boots Android 14 vendor/kernel images. This is the next go/no-go test. Full reasoning in [docs/02-android-halium-base.md](docs/02-android-halium-base.md).

### 2026-11-27 — Full backup of the stock device

Rooted stock Android 17 temporarily with **Magisk 31.1** (patched `init_boot_a` only) and dumped the device over `adb` with [scripts/backup-partitions.sh](scripts/backup-partitions.sh) and [scripts/collect-device-info.sh](scripts/collect-device-info.sh). Images and logs stay private (they contain IMEI, MACs and calibration data).

- 57 partition images, each verified against the device (size + SHA-256), both slots, including `super` (8.5 GB), `efs`, `persist`, `modem_userdata`, `mfg_data`.
- Device info snapshot: kernel config, live device tree, `lshal`, VINTF, vendor file lists, display / fold-state / sensor dumps, `dmesg`, `logcat`.

Findings:
- `fastboot fetch` is refused on felix (*Fetching restricted partition*).
- Magisk 31.1 has no superuser prompt anymore; `adb shell` root must be granted beforehand in the **Superuser** tab.
- `/dev/block/by-name` also exposes the whole UFS LUNs: `sda` (~256 GB, contains `userdata`), `sdb`/`sdc` (32 MiB), `sdd` (4 MiB). The `sda` GPT (31 partitions, 4 KiB sectors) is in [docs/logs/03-sda-gpt-layout.txt](docs/logs/03-sda-gpt-layout.txt).

### 2026-11-28 — Android 14 boots on the Android 17 bootloader ✅

Flashed the last Android 14 factory image for felix (`AP2A.240905.003`) partition by partition, **without** the bootloader, radio or the bootloader pieces in the image zip. Bootloader stays `felix-17.0`, baseband stays the Android 17 one.

- fastbootd (Android 14 kernel) starts → the Android 17 bootloader accepts the Android 14 boot chain.
- Android 14 boots; both IMEIs and the EID are reported → modem and `efs` intact.
- Both displays and both touchscreens work, Wi-Fi works.

| Property | Value |
|---|---|
| Build | `AP2A.240905.003`, security patch 2024-09-05 |
| Kernel | `5.10.198-android13-4-00050-g12f3388846c3-ab11920634` (GKI `android13-5.10`) |
| Baseband | `g5300q-260818-261007-B-16536936` (kept from Android 17) |
| Bootloader | `felix-17.0-16466937` (kept) |

The Halium 14 / Android 14 base is confirmed. Exact commands in [docs/02-android-halium-base.md](docs/02-android-halium-base.md).

### 2026-11-28 — Own kernel build boots on the device ✅

Built the felix kernel from Google's source (`android-gs-felix-5.10-android14-qpr3`, `5.10.198`) with `BUILD_AOSP_KERNEL=1`: GKI kernel + 247 vendor modules. Flashed `boot`, `vendor_kernel_boot`, `dtbo`, `vendor_dlkm`, `system_dlkm` and a `vbmeta` with verification disabled. Android 14 boots on it with displays, touch and Wi-Fi working. Details in [docs/05-kernel-build.md](docs/05-kernel-build.md).

### 2026-11-28 — Kernel with Halium options boots Android 14 ✅

Added the Halium options (`SYSVIPC`, namespaces, `DEVTMPFS`, `VT`, `FHANDLE`, `AUTOFS`, `SQUASHFS`, …) to **both** the GKI kernel and the device kernel through [kernel/halium.build.config](kernel/halium.build.config). Android 14 still boots on it; `/proc/sysvipc` exists and `devtmpfs` is available. Details in [docs/05-kernel-build.md](docs/05-kernel-build.md).

### 2026-11-28 — UBports kernel patches working on felix ✅

Applied UBports' GKI 5.10 Halium patches (AppArmor, binder, Bluetooth, Mali `find_get_pid` quirk) — see [kernel/patches/](kernel/patches/). Two needed small adaptations for felix's 5.10.198. The Mali quirk is active on the device (`gki_quirks: hooking find_get_pid symbol for mali_kbase module`). The binder patch is Halium-only: with it, stock Android hangs before the boot animation, as expected. Details in [docs/05-kernel-build.md](docs/05-kernel-build.md).

### 2026-11-28 — Base moved to Halium 16 / Android 16 / kernel 6.1

Found UBports' Pixel 9 port: Halium 16 on the Android 16 vendor, GKI 6.1, Ubuntu Touch 24.04-2.x — a Tensor Pixel with the same kernel layout as felix. felix will follow it: last Android 16 factory image (same bootloader-free downgrade), Google's felix 6.1 kernel trees on top of UBports' `android14-6.1-halium`. See [docs/06-reference-ports.md](docs/06-reference-ports.md) and the update in [docs/02-android-halium-base.md](docs/02-android-halium-base.md).

Android 16 (`CP1A.260505.005`) flashed the same bootloader-free way and boots: both displays, touch and Wi-Fi work, kernel 6.1, Android 17 bootloader and baseband kept.

### 2026-11-28 — Android 16 analysed, felix module list extracted

Kernel config gaps, kernel cmdline, HALs and fold sensors on the Android 16 base are compared with UBports' Pixel 9 port in [docs/07-android16-analysis.md](docs/07-android16-analysis.md). The `vendor_kernel_boot` module list (199 modules, GS201-specific) and the bootconfig are in [device/](device/), ready for the felix device repo.

### 2026-11-28 — First boot of Ubuntu Touch on the Pixel Fold ✅

The [google-felix](https://github.com/sandrrei/google-felix) device repo builds the kernel (6.1 GKI, UBports Halium patches, felix/GS201 modules), the boot images and the rootfs. Ubuntu Touch 24.04 boots to the Lomiri setup wizard and home screen, with touch, on-screen keyboard and SSH over USB. Issues found and fixed on the way are in [docs/08-first-boot.md](docs/08-first-boot.md). Next: show the shell on the right panel on fold/unfold.

### 2026-11-28 — One panel at a time with a qtmir patch ✅

Lomiri treated the cover panel as an external monitor (desktop shell on the cover, touchpad on the inner panel, no on-screen keyboard). A small [qtmir patch](tools/qtmir-build/patches/0001-felix-foldable-panels.patch), built in an arm64 container ([tools/qtmir-build/](tools/qtmir-build/)), now uses only the panel chosen by the Hall sensor, so Lomiri runs its normal shell with the keyboard: on the inner panel when open, on the cover when closed. The system compositor lays the panels out side by side so the unused one stays dark. Also found: after a compositor crash, the Android hwcomposer service must be restarted. Details in [docs/08-first-boot.md](docs/08-first-boot.md#the-qtmir-patch--working-). Next: switch panels live on fold/unfold.

![Lomiri on the inner panel (UI still 90° off)](docs/images/09-inner-panel-lomiri.jpg)

### 2026-11-28 — Cover panel works as a normal phone ✅

With the phone folded, Lomiri runs on the cover panel only: lock screen, password entry with the on-screen keyboard, and the home screen with the launcher. The fold state now comes from the `SW_LID` switch of the Hall sensor input device, and the qtmir log shows the value and the chosen panel (`qtmir.fold: ...`). Details in [docs/08-first-boot.md](docs/08-first-boot.md).

![Cover panel: lock screen, login with on-screen keyboard, home screen](docs/images/10-cover-panel-lomiri.jpg)

### 2026-11-28 — Inner panel upright ✅

The inner panel scans out in portrait while the accelerometer works in the landscape-held frame, so the UI was 90° off. A small addition to the qtmir orientation patch rotates the sensor readings for the inner panel (`QTMIR_INNER_SENSOR_ROTATION=270`). The cover panel now also follows the accelerometer (its left/right are mirrored relative to the sensor, `QTMIR_COVER_SENSOR_MIRROR=1`). Both panels show Lomiri upright and rotate correctly. Next: switch panels live on fold/unfold.

![Inner panel upright: landscape (hinge vertical) and portrait](docs/images/11-inner-panel-upright.jpg)

![Inner panel after login: home screen with the launcher, landscape and portrait](docs/images/12-inner-panel-home.jpg)

### 2026-11-29 — Live fold/unfold switching ✅

Opening or closing the phone now moves Lomiri to the other panel within about a second, without restarting the session: lock state, PIN, on-screen keyboard and rotation keep working. A third qtmir patch watches the Hall sensor's lid switch and re-applies the display configuration; the unused panel is switched off and its touchscreen stopped, and the cover follows the brightness setting. Wi-Fi also works: connected and installed my own app, [TechCard](https://github.com/sandrrei/techcard), from the OpenStore. Details in [docs/08-first-boot.md](docs/08-first-boot.md#live-panel-switching-on-foldunfold--working-).

![Cover panel: OpenStore, TechCard installed from it, and TechCard running](docs/images/13-cover-openstore-techcard.jpg)

The rear camera also works for photos and video in the Camera app; the front camera only shows a black preview.

![Camera app on the cover panel, rear camera](docs/images/14-rear-camera.jpg)

### 2026-11-29 — Audio ✅

Sound from the speaker: ringtones, and YouTube in the browser, with the volume keys working; recording from the microphone works too. PulseAudio loads the vendor audio HAL directly, and three things stopped it: it was missing the same TLS workaround the compositor uses, the Android 16 audio policy file has Bluetooth LE devices and a sample format the PulseAudio module does not know (it crashed on the first), and the phone has no headphone jack, which made jack detection abort. Fixed with an adapted audio policy file, a PulseAudio drop-in and a small virtual "headset jack" device. Details in [docs/08-first-boot.md](docs/08-first-boot.md#audio--speaker-working-).

### 2026-11-29 — Calls, SMS and LTE mobile data ✅

With my SIM in the tray (slot 1), calls work both ways with voice on the earpiece, SMS arrive, and mobile data runs on LTE: YouTube plays with Wi-Fi off. At first the modem stayed on 2G and lost data after the first call. The cause was a library between ofono and the modem: the Samsung modem sends its status updates in a format that library threw away. The Pixel 9a port already had a small fix for it, which I rebuilt for the newer library version here. Details in [docs/08-first-boot.md](docs/08-first-boot.md#cellular--calls-sms-and-lte-data-working-).

### 2026-11-29 — Display cutouts, USB and boot reliability

- The status bar no longer runs into the rounded corners and the cover's punch-hole camera. Each panel has its own avoidance areas and they swap when the phone is folded or unfolded.
- After a reboot, adb and SSH over USB now come up without replugging the cable.
- About every second boot the system compositor crashes inside the Mali GPU driver. It has done that since the first boot, and then the screen stayed black. The crash is still there, but the phone now recovers by itself within a few seconds. Finding the real cause in the driver is still open.

Details in [docs/08-first-boot.md](docs/08-first-boot.md#display-cutouts-per-panel).

Bluetooth also works: the phone pairs with my laptop and with a Bluetooth speaker, and YouTube plays through the speaker.

### 2026-11-29 — Both cameras on both panels ✅

The front camera now works too, and photos come out upright from both cameras, folded or open, in any position. Three things were missing:
- The front camera is one "logical" camera that uses the inner selfie camera when open and the cover's punch-hole camera when folded. It has to be told the fold state, or it stays black.
- Taking a front photo hung: the JPEG encoder needs the phone maker and model for the photo metadata, and those properties were not set.
- On the inner panel the preview and the saved photo need different rotation values, and the camera plugin had only one. I added a second one to the plugin ([patch](tools/qtubuntu-camera/0001-capture-orientation-override.patch)); it changes nothing on other phones.

Details in [docs/08-first-boot.md](docs/08-first-boot.md#cameras).

### 2026-11-29 — Pinned apps stay in the launcher across fold/unfold ✅

Pinned apps that were open when the phone was folded or unfolded disappeared from the side launcher once closed, until the next reboot. This was a Lomiri bug: when the launcher is given the app list again, which happens on every panel switch, it threw away every open app's icon, pinned or not. Fixed with a small Lomiri patch ([patch](tools/lomiri-launcher/0001-launcher-keep-pinned-apps-on-appmanager-change.patch)); it should affect any device whose shell switches screens. Details in [docs/08-first-boot.md](docs/08-first-boot.md#launcher-pins-lost-on-panel-switch).

### 2026-11-29 — Operator name and mobile data icon always shown ✅

Sometimes the status bar showed no operator and no mobile data icon, although calls and data worked. The network indicator numbers SIMs from the modem path (`/ril_0` → SIM 1, `/ril_1` → SIM 2); I had named them `/slot1` and `/slot2`, so both modems got the same number and the empty eSIM slot could overwrite the SIM's signal icon. Renamed in the oFono config; the icons now show on every boot, and the SIMs are labelled "SIM 1" and "SIM 2". Details in [docs/08-first-boot.md](docs/08-first-boot.md#operator-and-mobile-data-icons-missing).

### 2026-11-30 — Deep sleep ✅

The phone never suspended: every attempt failed (`suspend_stats`: 0 successes). With the screen off it stayed fully awake. Four things kept it up, found one by one from the kernel's "Pending Wakeup Sources" and the wakeup counters:
- the modem's "always-on" diagnostic logging (on in debug builds), which woke the CPU about 80 times a second and had written 2 GB of logs;
- Android's battery health service, woken by the battery events the kernel sends on every suspend;
- the fingerprint service, failing and restarting in a loop;
- Bluetooth: on suspend the kernel sent commands to the virtual Bluetooth device, the Android Bluetooth service took a wakelock for them and cancelled the suspend. Fixed with a one-line kernel patch, [submitted upstream](https://gitlab.com/ubports/porting/community-ports/android12/generic/kernel-android-common/-/merge_requests/12).

Now it suspends hundreds of times an hour, Bluetooth on or off. Idle, it used about 1.7 % an hour (7 h 40 min, 100 → 87 %, without a SIM). Details in [docs/08-first-boot.md](docs/08-first-boot.md#battery-deep-sleep).

### 2026-11-30 — Louder earpiece in calls ✅

The earpiece was a bit quiet in calls. The amplifier gain for the call path (`voice-handset`, `E AMP PCM Gain`) goes from 9 to 12 in an overlaid `mixer_paths.xml`; other paths are unchanged.

### 2026-11-30 — Deep sleep with a SIM, Wi-Fi and Bluetooth on

With a SIM in and Wi-Fi on, the phone was asleep only about 3 % of the time with the screen off. Three more things:
- Android's SystemSuspend waits up to 40 s before trying again after a few short suspends, and the battery drivers wake the phone every ~15 s, so it mostly waited awake. The backoff is now off (`prop.halium`).
- Wi-Fi: the chip woke the CPU for all the broadcast traffic on the LAN. A small service now puts it in suspend mode (broadcast/multicast filtered, ARP answered by the chip) while the screen is off, as Android does; messages to an open connection still arrive within seconds.
- The modem's RIL debug log wrote ~90 KB a minute; it is off now.

With Wi-Fi off it now sleeps about 77 % of the time; Bluetooth is the next thing to look at. Details in [docs/08-first-boot.md](docs/08-first-boot.md#battery-deep-sleep).

### 2026-12-01 — Waydroid with Android 16 ✅

There is no official Waydroid image for Halium 16, so I built one: LineageOS 23.2 (Android 16) from the [WayDroid-ATV](https://github.com/WayDroid-ATV) tree, with the host's GPU stack instead of Mesa. It boots to the Android home screen with the Play Store, sound and the Android keyboard, on both panels. Three changes were needed on top: two libbinder patches that WayDroid-ATV had reverted (Android has to reach the host's gralloc allocator through `/dev/host_binder`), a `waydroid-preinit` fix that kept that node usable, and PulseAudio accepting the Android audio service on its socket. Camera and rotation don't work yet. Details in [docs/08-first-boot.md](docs/08-first-boot.md#waydroid).

![Waydroid: Android 16 home screen and About phone on the cover panel](docs/images/20-waydroid-android16.jpg)

### 2026-12-01 — No PIN prompt on fold/unfold ✅

Folding or unfolding an unlocked phone asked for the PIN again. The new screen gets a new Lomiri shell, and its lock screen started shown. It now takes over the previous lock screen's state: unlocked stays unlocked, locked stays locked ([patch](tools/lomiri-greeter/0001-greeter-keep-the-lock-state-across-panel-switches.patch)). With this, Waydroid also stays open across a fold/unfold.

### 2026-12-03 — GPS, eSIM, Bluetooth audio and battery ✅

- **GPS** works with the location service (a fix in about 35 s outdoors).
  Waydroid has no GNSS HAL, so `felix-waydroid-gps` gives Android apps (Waze,
  Maps) the phone's position through a test location provider, only while an
  app asks for it.
- **eSIM**: the phone's eSIM sat on no modem slot, because on Android the
  telephony stack maps it at every boot. [`felix-simslots`](tools/simslots/)
  maps the SIM tray to slot 1 and the eSIM to slot 2 through the AIDL radio
  config HAL. The [USim](https://open-store.io/) app then downloads, installs
  and enables profiles: a Speedtest travel eSIM registered as SIM 2 next to the
  SIM tray and received its welcome SMS.
  Both profiles in the photos are for testing only: the 3GPP test profile
  ("Opencode SGP.22", 3GPP Test Network) and a Speedtest Travel trial
  ("BetterRoaming"). Neither is a personal subscription.

  | ![USim with two test profiles: the 3GPP test profile and a Speedtest Travel trial eSIM](docs/images/24-esim-usim-profiles.jpg) | ![Network indicator with SIM 1 (SIM tray) and SIM 2 (eSIM, here with the 3GPP test profile)](docs/images/25-esim-dual-sim-indicator.jpg) | ![Mobile settings with SIM 1 and SIM 2 for calls and messages (numbers covered)](docs/images/26-dual-sim-settings.jpg) |
  |---|---|---|
  | ![The Speedtest welcome SMS received on SIM 2, the eSIM (personal link covered)](docs/images/27-esim-sms-sim2.jpg) | ![The dialer asks which SIM to use for outgoing calls](docs/images/28-dual-sim-dialer.jpg) | |
- **Bluetooth audio** stuttered because the Settings app left device discovery
  running; with discovery off it is clean.
- **Battery**: only the panel in use stays powered (about 100 mA less with the
  screen on), and Waydroid sleeps with the screen off except for the apps in a
  user list.
- **Waydroid**: the window no longer gets stuck at the wrong size after a fold
  or a rotation ([hwcomposer patch](tools/waydroid-a16/felix-patches/hardware_waydroid/)),
  and the inner panel starts in the right orientation when the phone is opened
  ([qtmir patch](tools/qtmir-build/patches/0005-felix-start-new-screens-in-the-sensor-orientation.patch)).
  Apps that keep the screen on (Waze) keep the phone's screen on too.

### 2026-12-05 — Clean install fixed, build 2026-12-05 ✅

The first public image (2026-12-04) did not boot on a clean install. Four things
were wrong, and all are fixed in build 2026-12-05:

- **Permissions**: the overlay files in the build tree were 0600/0700, and the
  build copies them with their modes. `/usr/lib/aarch64-linux-gnu`, `/etc/systemd`,
  `/etc/udev` and `/etc/usb-moded` ended up readable by root only, so Lomiri could
  not start and USB networking stayed off. `build.sh` now resets the overlay modes
  before every build.
- **Old source**: the image was built from an older commit of the device repo,
  without the Greeter, Shell, boot spinner and Waydroid changes. It is now built
  from `main` again.
- **qtmir**: the library in the device repo did not yet have
  [patch 0005](tools/qtmir-build/patches/0005-felix-start-new-screens-in-the-sensor-orientation.patch),
  so apps kept the inner panel's size and orientation on the cover.
- **Flash steps**: `fastboot erase userdata` fails in fastbootd, so it now runs in
  the bootloader. `FLASH.md` also checks the download first and explains the
  fastbootd screen.

Tested with a clean install on my Pixel Fold by following `FLASH.md` step by step.

| ![fastbootd during the flash: expected, don't touch the menu (serial covered)](docs/images/29-fastbootd-screen.jpg) | ![Boot logo centred on the cover panel](docs/images/32-boot-logo-cover.jpg) |
|---|---|
| ![Before: System Settings kept the inner panel's size on the cover](docs/images/30-cover-settings-before.jpg) | ![After: System Settings fills the cover panel](docs/images/31-cover-settings-after.jpg) |

### 2026-12-08 — Fold/unfold without the turn and the ghost image ✅

Opening or closing the phone showed the new panel the wrong way round first, then
turned it with an animation, and for a moment an old image (the other panel's,
turned) before that. Three causes, three fixes:

- **Lomiri** applied the new screen's orientation only after the whole shell had
  loaded: Qt holds orientation changes back while the shell's supported
  orientations are still unknown, and the shell also built a second, unused shell
  for the panel going away. The new screen now starts in the sensor's orientation,
  without an animation, and the shell for the old panel is no longer built
  ([patch](tools/lomiri-shell/0002-shell-start-a-new-screen-in-the-right-orientation.patch)).
- **qtmir** missed [patch 0005](tools/qtmir-build/patches/0005-felix-start-new-screens-in-the-sensor-orientation.patch)
  in its build tree again; it is back.
- **Ghost image**: a panel that is switched on first shows the system compositor's
  last frame for it. Its backlight now stays off until the shell has drawn two
  frames on it ([qtmir 0006](tools/qtmir-build/patches/0006-felix-delay-panel-power-on.patch),
  [0007](tools/qtmir-build/patches/0007-felix-panel-on-when-drawn-and-fold-settle.patch),
  and `felix-panel-power` in the device repo).

The switch now takes about 1.3 s from the hinge to the image, with a short black
instead of the turn. The system compositor froze twice during these tests (cause
not found yet), both times with qtmir's hinge settle time lowered to 100 ms, so it
stays at 300 ms for now.

### 2026-12-15 — First VoLTE calls 🟡

The modem now registers to the carrier's IMS network from Ubuntu Touch, and test calls work in both directions with voice, using a script that talks to the modem's own IMS stack. It is not ready for daily use: oFono does not handle IMS calls yet. How it works: [docs/15](docs/15-volte-shannon-ims.md), tools in [tools/felix-ims-probe](tools/felix-ims-probe).

### Lomiri restarting on a panel switch (in progress)

Switching panels with Waydroid open sometimes restarted the whole session: Mir aborted (`BasicWindowManager::place_maximized() called for window not in a maximized or attached state`) while re-placing a window that had left the maximized state. A Mir patch that skips such a window instead of aborting is being built ([patch](tools/mir/0001-miral-don-t-abort-when-placing-a-window-that-is-no-longer-maximized.patch)).

---

## Building

The device adaptation and build instructions live in [google-felix](https://github.com/sandrrei/google-felix) (`./build.sh -b workdir`, then `prepare-fake-ota.sh` / `system-image-from-ota.sh`).

## Contributing

Testers, porters and anyone with a Pixel Fold are welcome.

Discussion: [UBports forum — Pixel Fold (felix) porting topic](https://forums.ubports.com/topic/12812/porting-google-pixel-fold-felix-halium-14-on-an-android-14-qpr3-vendor-without-vndk)

- Open an issue to report progress, bugs or findings
- Join the UBports porting channels on Telegram
- Please share logs (`dmesg`, `journalctl`, `logcat` from Halium) with any bug report

### Upstream contributions

Fixes found while porting felix that are useful beyond this device are sent upstream:

| Project | What | Link |
|---|---|---|
| Halium kernel (`kernel-android-common`, `android14-6.1-halium`) | Bluetooth: don't register the HCI suspend notifier for vhci, so the device can suspend with Bluetooth on | [MR !12](https://gitlab.com/ubports/porting/community-ports/android12/generic/kernel-android-common/-/merge_requests/12) |
| `qtubuntu-camera` | Optional per-camera capture orientation, for devices whose preview and photos need different rotations | [MR !33](https://gitlab.com/ubports/development/core/hybris-support/qtubuntu-camera/-/merge_requests/33) |
| Lomiri | Launcher keeps pinned apps when the application manager is set again (e.g. on fold/unfold) | [MR !374](https://gitlab.com/ubports/development/core/lomiri/-/merge_requests/374) |
| `lomiri-indicator-network` | Modems whose oFono path doesn't end in `_0`/`_1` share index -1 and overwrite each other's icon | [Issue #122](https://gitlab.com/ubports/development/core/lomiri-indicator-network/-/work_items/122) |
| Waydroid | Findings on Halium 16 hosts (no HALIUM_16 vendor channel; HALIUM_13 images don't work) | [waydroid#1571](https://github.com/waydroid/waydroid/issues/1571) |

## Support

This port is a personal, unpaid project built in my spare time on my own device. If it is useful to you, or you would like to see Ubuntu Touch running well on foldables, you can support the work:

[![Donate using Liberapay](https://liberapay.com/assets/widgets/donate.svg)](https://liberapay.com/sandrrei/donate)

Testing, bug reports and spreading the word help just as much.

## References

- [UBports porting guide](https://docs.ubports.com/en/latest/porting/introduction/Intro.html)
- [Halium](https://halium.org)
- [LineageOS — Pixel Fold (felix)](https://wiki.lineageos.org/devices/felix/)
- [Google — Pixel Fold repair manual v2.0 (PDF)](https://storage.googleapis.com/support-kms-prod/jJnEt2aDsUok8MVwEzzUP5BPfPB0GyxpvMvD): disassembly, part locations and connectors, useful when tracing hardware such as the hall sensor, panels and cameras
- [Official Google repair guides for Pixel devices (XDA index)](https://xdaforums.com/t/official-google-repair-guides-for-pixel-phones-watches-4-5-and-buds-2a-october-27-2026-they-added-the-fitbit-edge.4547805/): links to the Pixel Fold repair manual and the Service Bill of Materials (SBOM v4.3, part numbers)
- [UBports forum](https://forums.ubports.com)

## License

To be defined (kernel and Android-derived components keep their original licenses).

### Boot splash on the cover panel

`lomiri-system-compositor` turns both panels on at (0,0) during boot, and its
spinner draws one fullscreen surface per panel. The inner panel's 1840-px-wide
surface covered the cover panel, so on a folded phone the logo was drawn off
centre and cut off on the right.

The overlay wraps `/usr/bin/lomiri-system-compositor-spinner`: the wrapper
reads the lid switch (`felix-fold-state`) and starts the real spinner with
`-o 2` (cover panel) when folded or `-o 1` (inner panel) when open.

The boot sequence on both panels: the Google logo comes from the bootloader,
then the spinner takes over while Lomiri starts.

| Google logo, folded | Google logo, open |
|---|---|
| ![Google boot logo on the cover panel](docs/images/19-boot-google-cover.jpg) | ![Google boot logo on the inner panel](docs/images/20-boot-google-inner.jpg) |

| Folded, before | Folded, after | Open, after |
|---|---|---|
| ![Boot spinner off centre on the cover panel](docs/images/21-boot-spinner-cover-before.jpg) | ![Boot spinner centred on the cover panel](docs/images/22-boot-spinner-cover-after.jpg) | ![Boot spinner centred on the inner panel](docs/images/23-boot-spinner-inner-after.jpg) |

On the inner panel the spinner is drawn in the panel's native (portrait)
orientation, so it looks rotated when the phone is held in landscape. This is
how the spinner works on every device; it does not read the rotation sensor.

Since 2026-12-08 the spinner shows Yumi, the UBports robot, with "Pixel Fold"
underneath, gently "breathing" with the dots: a small spinner patch
([tools/lsc-spinner](tools/lsc-spinner/0001-spinner-device-logo-and-breathing.patch))
draws `/usr/share/felix/boot-logo.png` when it exists, at the size and with the
animation set by the felix wrapper (`SPINNER_LOGO_GU`, `SPINNER_LOGO_BREATHE`).
Build it with `tools/lsc-spinner/build.sh`.

The Google logo also stays on screen 1.5 s less: `device-hacks` waited up to
5 s on every boot for a Wi-Fi module parameter (`bcmdhd*/idauth_enable`) that
the Pixel Fold's driver (`bcmdhd4389`) does not have, and lightdm waits for
`device-hacks`. lightdm now starts ~15.5 s after the kernel starts instead of
~17 s; most of the rest is the Android/Halium bring-up and lightdm waiting for
`network.target` (through `systemd-user-sessions`).

### Waydroid GPU acceleration

Android in Waydroid renders with the Mali-G710
(`GLES: ARM, Mali-G710, OpenGL ES 3.2`), not SwiftShader.

Three things were needed:

1. **Host libraries.** The Pixel `libGLES_mali.so` needs a newer `libc++` than the
   LineageOS 23.2 image (`std::__1::__hash_memory`), and the Pixel gralloc mapper
   (`mapper.pixel.so`) needs the Pixel `libdmabufheap.so` (`BufferAllocator`). Both
   are linked from `/vendor_extra` (the host `/vendor`) through
   `/var/lib/waydroid/overlay/vendor/lib{,64}/`.
2. **Mali driver.** `ro.hardware.egl=mali` and `ro.hardware.vulkan=mali` in
   `waydroid_settings`. `waydroid-init` only recognises GPUs with a DRM render node,
   and the GS201 Mali uses `/dev/mali0`.
3. **`ro.hardware.gralloc=android`.** With this value, `hwcomposer.waydroid` hands
   the GPU buffers to Lomiri over `android_wlegl`. With `default` it copies them
   through the CPU, and with Pixel gralloc buffers that path showed a black window.

`felix-waydroid-gpu` in the device repo sets all of this before every container
start (drop-in `waydroid-container.service.d/zz-felix-gpu.conf`).

Known issues:

- Google Camera aborts in `aion_context.cc` (it tries to use the Edge TPU, which
  is not available in the container).

### Waydroid: notifications in the messaging menu

**Why.** Android apps in Waydroid (WhatsApp, Telegram) only played their sound: nothing
showed on the Ubuntu Touch side, so a message was easy to miss.

**How it works.**

1. Waydroid 1.6 can forward Android notifications to the host, but only with the Android
   property `persist.waydroid.forward_notifications=true`, read when Android starts.
   `WayDroidService` then registers a notification listener and sends each notification
   to `org.freedesktop.Notifications`. Lomiri shows it as a bubble that disappears after
   a few seconds.
2. Lomiri keeps a notification in the messaging menu (the envelope) only when it comes
   through Postal (`com.lomiri.Postal`). `felix-waydroid-notify` (a user service) watches
   Waydroid's notifications on the session bus and posts the ones from chat apps to
   Postal, under the app's legacy id (`_waydroid.<package>`, the desktop file Waydroid
   creates). The phone vibrates, the entry stays in the menu, and tapping it opens the
   app. When Android removes the notification (read or dismissed on the Android side),
   the entry leaves the menu.
3. For legacy apps Postal runs a push helper,
   `/usr/lib/lomiri-push-service/legacy-helpers/<app id>`. Without one it drops the
   notification. The image has a pass-through helper for common chat apps (WhatsApp,
   Telegram, Signal, Element, Messenger, Instagram, Discord, Viber, LINE, Google
   Messages, Teams, Threema, Conversations, Snapchat, LinkedIn), plus Google Play services
   sign-in prompts (shown as "Google Play services"; tapping opens Waydroid).
4. The first time an app posts, the service adds it to *System Settings > Notifications*,
   where it can be switched off.

Other chat apps can be added in `~/.config/felix/waydroid-notify`; without their own
helper they show up as "Waydroid messages":

```
apps=com.example.chat
sound=0      # 1 = also play the Lomiri sound (the Android app plays its own)
vibrate=1
```

Turn the forwarding on after reinstalling Waydroid (the service also does it at start):

```
waydroid prop set persist.waydroid.forward_notifications true
waydroid session stop      # then open Waydroid again
```

Test without waiting for a message: `cmd notification post` from `waydroid shell` is
rejected by Android (it runs as root, not as an app). An Android timer works:
`sudo waydroid shell -- am start -a android.intent.action.SET_TIMER --ei android.intent.extra.alarm.LENGTH 20 --ez android.intent.extra.alarm.SKIP_UI true`
(the Clock is not a chat app, so add `apps=com.android.deskclock` for the test).

### Waydroid: registering the device with Google

Google treats a new Waydroid install as an uncertified device. Register its Android ID
(the Google Services Framework ID) once per install, at
[google.com/android/uncertified](https://www.google.com/android/uncertified), signed in
with the same Google account. A reinstalled Waydroid gets a new ID and needs a new
registration.

On this Android 16 image the ID is no longer in `com.google.android.gsf`; it is in
Google Play services' database. With Waydroid running:

```
sudo waydroid shell -- sh -c 'ANDROID_RUNTIME_ROOT=/apex/com.android.runtime ANDROID_DATA=/data ANDROID_TZDATA_ROOT=/apex/com.android.tzdata ANDROID_I18N_ROOT=/apex/com.android.i18n sqlite3 /data/data/com.google.android.gms/databases/gservices.db "select * from main where name = \"android_id\";"'
```

It prints `android_id|<number>`; paste the number on the page. The ID is personal:
do not publish it. Registration can take from minutes to a few hours; then restart
Waydroid (`waydroid session stop` and open it again).

### Waydroid: protecting the images and backing up

**Why.** This port runs its own Android 16 Waydroid images (there is no official
HALIUM_16 image). Apps such as Waydroid Helper have buttons to install, reset or
uninstall Waydroid. Pressed by mistake, they can delete the images or the Android
app data (WhatsApp chats, logins), or point Waydroid at the official images, which
do not work with this host and with Android 16 app data.

How the setup is laid out:

- The images (`system.img`, `vendor.img`) are in `/home/phablet/waydroid-images`,
  and `/etc/waydroid-extra/images` links to them. That is Waydroid's
  "preinstalled images" folder, so a `waydroid init` uses these images instead of
  downloading others.
- `/var/lib/waydroid/waydroid.cfg` has no custom properties; `waydroid init`
  recreates it as it is.
- The GPU, camera and power settings live in `/var/lib/waydroid/overlay` and in
  the app data, and the `felix-*` services set them again on every container start.

**Lock the images.** An immutable file cannot be replaced or deleted, not even by
root. Waydroid only reads the images, so it keeps working:

```
sudo chattr +i ~/waydroid-images/system.img ~/waydroid-images/vendor.img ~/waydroid-images
lsattr -d ~/waydroid-images; lsattr ~/waydroid-images
```

Unlock before copying newly built images (and lock again afterwards):

```
sudo chattr -i ~/waydroid-images ~/waydroid-images/*.img
```

**Back up** the app data and the Waydroid configuration. On the phone:

```
waydroid session stop
sudo tar -C / --numeric-owner --xattrs -cpzf /home/phablet/wd-backup.tgz \
  home/phablet/.local/share/waydroid home/phablet/.config/felix \
  var/lib/waydroid/waydroid.cfg var/lib/waydroid/waydroid_base.prop \
  var/lib/waydroid/overlay var/lib/waydroid/lxc var/lib/waydroid/host-permissions
sudo chown phablet: ~/wd-backup.tgz
```

On the computer, copy it with the images and encrypt it (it holds private app data):

```
mkdir -p ~/backups/waydroid-$(date +%F) && cd ~/backups/waydroid-$(date +%F)
scp phablet@<phone-ip>:wd-backup.tgz .
scp phablet@<phone-ip>:waydroid-images/system.img phablet@<phone-ip>:waydroid-images/vendor.img .
gpg --symmetric --cipher-algo AES256 wd-backup.tgz && rm wd-backup.tgz
ssh phablet@<phone-ip> rm wd-backup.tgz
```

**Restore.** Decrypt (`gpg -d wd-backup.tgz.gpg > wd-backup.tgz`), copy it to the
phone (and the images to `~/waydroid-images/` if they are gone), then:

```
waydroid session stop; sudo systemctl stop waydroid-container
sudo tar -C / --numeric-owner --xattrs -xpzf ~/wd-backup.tgz
sudo systemctl start waydroid-container
```
