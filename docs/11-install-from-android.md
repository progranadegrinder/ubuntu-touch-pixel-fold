# 11 — Installing the port from stock Android (clean install)

This is the start-to-finish path for a device that is **not** yet running the
port: a Pixel Fold (`felix`) on stock Android, or on any other OS. It replaces
the whole system and **erases all user data**. For updating a device that
already runs the port without wiping it, see
[10-updating-a-running-device.md](10-updating-a-running-device.md) instead.

> **Using the prebuilt images? Follow [INSTALL.md](../INSTALL.md) instead**: one page with
> every command. This page has the background, and the path for people who build the
> images themselves.

## Prerequisites

- A **non-carrier** Pixel Fold with **OEM unlocking available**. Carrier-locked
  units (e.g. Verizon) usually have a permanently locked bootloader and **cannot**
  be used — check *Developer options → OEM unlocking* is toggleable before starting.
- A computer with `adb` and `fastboot` (Android platform-tools) and a good USB-C cable.
- A Linux build environment to build the images (Docker, ~60 GB free). The build
  itself is in [08-first-boot.md](08-first-boot.md#build).
- Time, and a charged phone.

## ⚠️ The hard safety rules

The Pixel Fold has **anti-rollback = 2**. Flashing an older bootloader or radio
can **permanently brick** the device.

- **Never** flash `bootloader`, `radio`, or any `bootloader-felix-*.img` / `radio-felix-*.img`.
- **Never** run a factory `flash-all.sh` that includes the bootloader/radio.
- Keep the stock **Android 17 bootloader and baseband**. Everything here flashes
  on top of them.
- `vbmeta` is only ever flashed with verification disabled.

> **Check the slot first.** `fastboot getvar current-slot` must say `a`. If it says `b`,
> stop: see "Check the slot" in [INSTALL.md](../INSTALL.md). Slot A may hold an older
> bootloader, and switching to it can leave the phone unable to start.

## Step 1 — Unlock the bootloader (erases data)

Enable *Developer options → OEM unlocking* and *USB debugging*, then:

```sh
adb reboot bootloader
fastboot flashing unlock      # confirm on the phone; this wipes userdata
```

## Step 2 — Back up the stock device (recommended)

Before overwriting anything, keep a byte-exact copy of the stock partitions —
especially `efs` / `persist` / `modem` (IMEI, calibration). Full procedure (needs
temporary Magisk root on stock Android):
[03-backup-procedure.md](03-backup-procedure.md). Keep the backup off the phone.

## Step 3 — Put the device on the Android 16 base (bootloader-free)

Halium needs the felix **Android 16 vendor** underneath. Flash the last Android 16
factory image **partition by partition, without** the bootloader/radio pieces, so
anti-rollback is never touched. Exact commands and reasoning:
[02-android-halium-base.md](02-android-halium-base.md).

Coming from another OS (not stock Android)? Same thing — you still need the felix
Android 16 vendor underneath, so do this step regardless of what is on the phone now.

## Step 4 — Get the images

**Easiest:** download the prebuilt image from the Downloads section of the
[README](../README.md#downloads), verify it with `sha256sum -c SHA256SUMS`, and
skip to step 5.

**Or build it yourself:**

```sh
cd ~/dev/google-felix
./build.sh -b workdir
./build/prepare-fake-ota.sh out/device_felix.tar.xz ota
./build/system-image-from-ota.sh ota/ubuntu_command out
```

Details and troubleshooting: [08-first-boot.md](08-first-boot.md#build).

## Step 5 — Flash Ubuntu Touch

First turn off verified boot: step 3 flashed the stock `vbmeta`, with the
verification on. In the bootloader, with the `vbmeta.img` of the same Android 16
factory image:

```sh
fastboot --disable-verity --disable-verification flash vbmeta_a vbmeta.img
```

(This needs the data erased afterwards, which this step does anyway.)

Then slot A only; bootloader and radio untouched. Full command list:
[08-first-boot.md](08-first-boot.md#flashing). In short: flash `boot`, `init_boot`,
`vendor_boot`, `vendor_kernel_boot` and `dtbo`, reboot to fastbootd, resize
`system_a` and flash `rootfs.img` to it, then go back to the bootloader
(`fastboot reboot bootloader`) to `erase userdata` and `metadata`, and reboot.
The erase fails in fastbootd. [INSTALL.md](../INSTALL.md) has the exact commands.

## Step 6 — First boot

The initrd formats `userdata` and boots Ubuntu Touch to the Lomiri setup wizard.
What works out of the box (displays, fold switching, calls, SMS, LTE, Wi-Fi,
audio, cameras, Bluetooth, Waydroid) is tracked in
[08-first-boot.md](08-first-boot.md#what-works) and the README support matrix.

## Step 7 — Optional: Waydroid root + Play Integrity

For Android apps that check device integrity (banking, gov apps), enable the
opt-in Magisk + Play Integrity recipe: [09-waydroid-magisk.md](09-waydroid-magisk.md).
Off by default.

## Later: updating without a reflash

Once the port runs, userspace changes can be applied live without wiping:
[10-updating-a-running-device.md](10-updating-a-running-device.md).

## Going back to Android

Use the Android 16 procedure in [02-android-halium-base.md](02-android-halium-base.md);
it runs `wipe-super`, which restores the stock `super` layout. Again: do **not**
flash the bootloader or radio.
