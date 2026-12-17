# Installing Ubuntu Touch on the Google Pixel Fold (felix)

One guide for every build. What changed in a build is in the `CHANGES.md` of its
folder. The newest copy of this file is always in
[the repository](https://github.com/sandrrei/ubuntu-touch-pixel-fold/blob/main/INSTALL.md).

Unofficial, work in progress, at your own risk. Only for the first Pixel Fold
(`felix`). Built with AI assistance.

| What do you want to do? | Go to |
|---|---|
| Install on a phone that runs Android | Parts 1, 2, 3 and 4 |
| Install again on a phone that already runs this port | Parts 1, 3 and 4 |
| Add Android apps (Waydroid) | Part 5 |
| Update the Waydroid images | Part 6 |
| Something went wrong | Part 7 |

**Parts 2 and 3 erase everything on the phone.**

## Rules that prevent a dead phone

The Pixel Fold has anti-rollback. An older bootloader can make it **unusable for
good**.

- **Never** flash `bootloader-felix-*.img` or `radio-felix-*.img`.
- **Never** run `flash-all.sh` or `flash-all.bat` of a factory image.
- **Never** lock the bootloader again while this port is installed.
- If a command fails in a way this guide does not mention, stop and ask.

## What is in the share

| Folder | Content |
|---|---|
| `felix-ut-<date>` | Ubuntu Touch: `boot.img`, `init_boot.img`, `vendor_boot.img`, `vendor_kernel_boot.img`, `dtbo.img`, `rootfs.img`. `device_felix.tar.xz` is only for people who build |
| `felix-waydroid-<date>` | The Android images for Waydroid (optional) |
| `waydroid` | A copy of the newest Waydroid images, for `felix-waydroid-setup`. No need to download it by hand |

Take the newest date. Every folder has a `SHA256SUMS` to check the download.

## Part 1: before you start

You need:

- a computer with `adb` and `fastboot`
  ([platform-tools](https://developer.android.com/tools/releases/platform-tools)) and a
  good USB-C cable,
- the battery above 50 %,
- a copy of everything on the phone that you want to keep.

Download the newest `felix-ut-<date>` folder, open a terminal in it and check it:

```sh
sha256sum -c SHA256SUMS
```

Every line must end in `OK`. If one does not, download that file again.

**Starting the bootloader:** power off, then hold Volume-Down + Power.
**A forced restart:** hold Power for about 10 seconds.

### Check the slot

The phone has two copies of its system, A and B. This guide is for slot **A**. In the
bootloader:

```sh
fastboot getvar current-slot
```

It must say `current-slot: a`.

**If it says `b`, stop, and do not switch the slot with fastboot.** Slot A may hold an
older bootloader, and then the phone does not start any more
([Google's warning](https://developers.google.com/android/images)). While Android is
still on the phone, install the **full OTA image** of the same, newest Android version
with `adb sideload` ([Google's instructions](https://developers.google.com/android/ota)).
It goes to the other slot and brings the current bootloader with it. Start Android once
and check the slot again. This was not tested for this port: if anything is different,
ask first (Part 7).

## Part 2: from Android to the Android 16 base

Skip this part if the phone already runs this port.

**1. Update Android** to the newest version in its settings. This gives the bootloader
and radio that this port keeps.

**2. Unlock the bootloader.** In Android: Settings, About phone, tap *Build number*
seven times; then System, Developer options, turn on *OEM unlocking* and *USB
debugging*. If *OEM unlocking* cannot be turned on (phones sold by some carriers),
this port cannot be installed.

```sh
adb reboot bootloader
fastboot flashing unlock        # confirm on the phone; erases it
```

**3. Recommended: back up the partitions** with the identity of your phone (IMEI,
calibration): [docs/03](https://github.com/sandrrei/ubuntu-touch-pixel-fold/blob/main/docs/03-backup-procedure.md).
Keep that copy private.

**4. Download the factory image** of Android 16 for `felix`, build `CP1A.260505.005`,
from [Google](https://developers.google.com/android/images#felix). Unpack it, then
unpack the `image-felix-*.zip` inside it, and open a terminal in that last folder. You
only need files of that inner folder.

**5. Flash it piece by piece.** In the bootloader, slot A (see Part 1):

```sh
fastboot flash boot_a boot.img
fastboot flash init_boot_a init_boot.img
fastboot flash dtbo_a dtbo.img
fastboot flash vendor_kernel_boot_a vendor_kernel_boot.img
fastboot flash pvmfw_a pvmfw.img
fastboot flash vendor_boot_a vendor_boot.img
fastboot flash vbmeta_a vbmeta.img
fastboot flash vbmeta_system_a vbmeta_system.img
fastboot flash vbmeta_vendor_a vbmeta_vendor.img
fastboot reboot fastboot
```

The phone now shows a **FASTBOOTD** menu with a warning triangle. That is expected: do
not choose anything on the phone.

```sh
fastboot wipe-super super_empty.img
fastboot flash system system.img
fastboot flash system_dlkm system_dlkm.img
fastboot flash system_ext system_ext.img
fastboot flash product product.img
fastboot flash vendor vendor.img
fastboot flash vendor_dlkm vendor_dlkm.img
fastboot reboot bootloader
fastboot erase userdata
fastboot erase metadata
fastboot reboot
```

**6. Let Android 16 start once** to see that the phone works. Do not sign in to a
Google account and do not install updates.

**7. Turn off verified boot.** Go back to the bootloader, in the same folder:

```sh
fastboot --disable-verity --disable-verification flash vbmeta_a vbmeta.img
```

Without this step Ubuntu Touch may not start. Android will not start any more either,
until its data is erased: go on with Part 3.

## Part 3: flash Ubuntu Touch

Open a terminal in the `felix-ut-<date>` folder. **This erases the phone.**

**1. In the bootloader:**

```sh
fastboot flash boot_a boot.img
fastboot flash init_boot_a init_boot.img
fastboot flash vendor_boot_a vendor_boot.img
fastboot flash vendor_kernel_boot_a vendor_kernel_boot.img
fastboot flash dtbo_a dtbo.img
fastboot reboot fastboot
```

**2. In fastbootd** (the menu with the warning triangle):

```sh
fastboot delete-logical-partition product_a
fastboot delete-logical-partition system_ext_a
fastboot resize-logical-partition system_a 4718592000
fastboot flash system_a rootfs.img
fastboot reboot bootloader
```

Harmless messages: `Invalid sparse file format at header magic`, and that `product_a`
or `system_ext_a` does not exist (removed by an earlier install).

**3. Back in the bootloader** (erasing fails in fastbootd):

```sh
fastboot erase userdata
fastboot erase metadata
fastboot reboot
```

## Part 4: first start

- It can take a few minutes. If the screen stays black or the start repeats, hold Power
  for about 10 seconds and try again. Two or three tries can be needed.
- The setup opens on the display in use. Open or close the phone to move it.
- **Type `fx` in the Terminal** for a menu with useful commands, features to switch on
  and off, and a report for asking for help. (builds after 2026-12-06: help and report)
- **eSIM:** install USim from the OpenStore. After switching a profile on or off, run
  `sudo systemctl restart ofono`. If there is still no network, switch the profile off
  and on again, then restart oFono once more.
- **SSH over USB**, for people who want it:
  [docs/13](https://github.com/sandrrei/ubuntu-touch-pixel-fold/blob/main/docs/13-flash-and-ssh.md).
- **Do not install system updates** from System Settings: they replace files of this
  port. Updates of apps are fine.

## Part 5: Android apps (Waydroid, optional)

On the phone, in the Terminal, on Wi-Fi:

```sh
felix-waydroid-setup
```

It downloads about 1.5 GB, checks it and sets Waydroid up. New, not yet tested on a
clean install. Google Play is not included, because it may not be redistributed; what
you can add yourself is in
[docs/14](https://github.com/sandrrei/ubuntu-touch-pixel-fold/blob/main/docs/14-waydroid-public-image.md).

## Part 6: update the Waydroid images

Your Android apps and data stay. Copy `system.img`, `vendor.img` and `SHA256SUMS` of the
newest `felix-waydroid-<date>` folder to one folder on the phone, and in the Terminal, in
that folder:

```sh
sha256sum -c SHA256SUMS && {
  sudo waydroid session stop
  sudo systemctl stop waydroid-container
  cp system.img vendor.img ~/waydroid-images/
  sudo systemctl start waydroid-container
}
```

Do not use `felix-waydroid-setup --force` for an update: it starts over.

## Part 7: problems

| What you see | What to do |
|---|---|
| `fastboot` does not find the phone | Another cable or USB port; on Linux also try with `sudo` |
| Black screen or repeated start | Hold Power for 10 seconds, up to three times |
| Only a battery picture when plugged in | Charging mode: hold Power for 10 seconds |
| Never starts after coming from Android | Part 2 step 7 (verified boot), then Part 3 again |
| Back to Android | Part 2 steps 4 and 5. Not the bootloader, not the radio, not `flash-all` |

**Ask for help:** type `fx`, choose the report, look through it, and post it with your
question in the
[XDA thread](https://xdaforums.com/t/wip-os-ubuntu-touch-24-04-waydroid-android-16-for-google-pixel-fold-felix-built-with-ai-assistance.4811353/)
or as a [GitHub issue](https://github.com/sandrrei/ubuntu-touch-pixel-fold/issues). If
the phone does not start, write the last command and its full message.
