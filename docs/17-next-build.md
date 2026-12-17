# Next build: what to put in

One list of what is waiting, so that nothing is forgotten when something is
built. Tick an item in the same commit that adds it. Started 2026-12-17.

How to build and install: Waydroid image, see
[tools/waydroid-a16/README.md](../tools/waydroid-a16/README.md), "Updating the
image, step by step". Ubuntu Touch image, see
[google-felix](https://github.com/sandrrei/google-felix).
What could go upstream: [16-upstream-status.md](16-upstream-status.md).

## Next Ubuntu Touch image (google-felix overlay)

Ready in the overlay, check them on a clean install:

- [ ] `fx` menu with help and on/off entries (charge limit, Android Auto bridge, SMS codes)
- [ ] `felix-report`: one file with the logs for a bug report, private data replaced
- [ ] `felix-charge-limit`: stop charging at 80 %, off by default
- [ ] double tap to wake on both displays, switch in System Settings (Gestures), off by default. Needs the new `libhidlsensorfw-qt5.so.1.0.0` in the overlay; configuration without `log=1`
- [ ] `felix-aa-mode`: the car's Android Auto from Waydroid or from Ubuntu Touch
- [ ] fingerprint bridge v3
- [ ] `felix-data-watchdog` with the DNS check
- [ ] `felix-waydroid-power`: Android leaves Doze before anything else when the screen comes on
- [ ] kernel patch `0002-pcie-exynos-keep-normal-link-starts-out-of-dmesg` (needs a new `vendor_kernel_boot`)

Check before building:

- [ ] every file in `usr/libexec/felix/` and `usr/bin/` is executable: `git ls-files -s overlay/system/usr/libexec/felix overlay/system/usr/bin | grep ^100644` shows only data files
- [ ] each new service has its link in `multi-user.target.wants/`
- [ ] no private data: names, numbers, addresses, Wi-Fi names

With the release:

- [ ] folder `felix-ut-<date>` with the images, a `CHANGES.md` and `SHA256SUMS`; no `FLASH.md` any more, the steps are in `INSTALL.md` (repository and main folder of the share: keep both the same)
- [ ] README: "Problems? Type `fx` in the Terminal and choose the report", and what the report contains
- [ ] mark features without a clean-install test as "new, not yet tested on a clean install"

## Next Waydroid image

- [ ] `external_stagefright-plugins/0001` (video in Facebook): built 2026-12-17, not on the test phone yet; after installing it, remove the overlay file from the phone, step 5 of the guide
- [x] upload to the share: dated folder, and a copy in `waydroid`, because `felix-waydroid-setup` downloads only from there (2026-12-17; the same for every new image)

## To look into (found with `felix-report` on 2026-12-17)

- [ ] Something asks for Android's battery health service once a second (`IHealth/default` in `dmesg`), stopped by `felix-power-tweaks`: find who, and whether it costs battery
- [ ] `media-hub` crashed once (BUS, 00:26:38) and restarted by itself: see the Pure Maps problem

- [ ] Waking the display takes 0.5 to 0.8 s, with the taps and with the power button: find where the time goes
- [ ] Automatic brightness still needs work
- [ ] The first picture after folding or unfolding is sometimes black and white for a moment (minor)

## New hardware and features, not started

- [ ] Wi-Fi calling (VoWiFi). After VoLTE: the same modem interface, but the calls go through an encrypted tunnel (ePDG) over Wi-Fi. The carrier configuration of MEO allows it
- [ ] NFC, reading and writing tags. The chip is an `st21nfc`; `felix-power-tweaks` stops its service today to save battery. First step: `nfcd` with the binder plugin
- [ ] Contactless payments. Depends on NFC, and on a bank or wallet application that accepts this phone: may not be possible
- [ ] UWB. The kernel has `aoc_uwb_*` devices. First find out whether anything on Ubuntu Touch could use it

## Next time System Settings (or Lomiri) is built

- [ ] System Settings, Battery page: switch for the charge limit (`felix-charge-limit 80` / `off`). It needs root: use a small D-Bus service or a file that a service watches, not sudo. Hide it on devices without `charge_stop_level`
- [x] Double tap to wake: the switch that Ubuntu Touch already has, through `DoubleTapToWake` in `felix.yaml` (2026-12-17, no build needed)
- [ ] Double tap to turn the screen off: empty area of the lock screen

## Next time sensorfw is built

- [x] Double tap to wake (patch 0003, 2026-12-17)
- [ ] Double tap to wake, tuning: count the first tap as "phone was asleep" from 90 ms, not 50; arm the sensor faster

## Next time the oFono plugin is built

- [ ] Replace our `0002` by the upstream change (PR #70); `0003` is in upstream 1.1.39

## Before updating to Ubuntu Touch 24.04-2.3

- [ ] Compare the files we replaced: repowerd, lomiri-push-service, bluebinder, sensorfw, ofono-binder-plugin, qtmir
