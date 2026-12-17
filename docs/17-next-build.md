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
- [ ] fingerprint bridge v3
- [ ] `felix-data-watchdog` with the DNS check
- [ ] `felix-waydroid-power`: Android leaves Doze before anything else when the screen comes on
- [ ] kernel patch `0002-pcie-exynos-keep-normal-link-starts-out-of-dmesg` (needs a new `vendor_kernel_boot`)

Check before building:

- [ ] every file in `usr/libexec/felix/` and `usr/bin/` is executable: `git ls-files -s overlay/system/usr/libexec/felix overlay/system/usr/bin | grep ^100644` shows only data files
- [ ] each new service has its link in `multi-user.target.wants/`
- [ ] no private data: names, numbers, addresses, Wi-Fi names

With the release:

- [ ] `FLASH.md`: start from the corrected one in `out-release-20261206` (with step 0, `vbmeta`), and make `SHA256SUMS` after the last change to it
- [ ] README: "Problems? Type `fx` in the Terminal and choose the report", and what the report contains
- [ ] mark features without a clean-install test as "new, not yet tested on a clean install"

## Next Waydroid image

- [ ] `external_stagefright-plugins/0001` (video in Facebook); then remove the overlay file from the phone, step 5 of the guide
- [ ] upload the new `system.img`, `vendor.img` and `SHA256SUMS` to the folder `waydroid` of the public share too: `felix-waydroid-setup` downloads only from there. On 2026-12-17 it still had the images of 12-06, while the newer ones were in `waydroid-felix-a16-20261211`

## To look into (found with `felix-report` on 2026-12-17)

- [ ] Something asks for Android's battery health service once a second (`IHealth/default` in `dmesg`), stopped by `felix-power-tweaks`: find who, and whether it costs battery
- [ ] `media-hub` crashed once (BUS, 00:26:38) and restarted by itself: see the Pure Maps problem

## Next time System Settings (or Lomiri) is built

- [ ] System Settings, Battery page: switch for the charge limit (`felix-charge-limit 80` / `off`). It needs root: use a small D-Bus service or a file that a service watches, not sudo. Hide it on devices without `charge_stop_level`
- [ ] Double tap to wake: the switch that Ubuntu Touch already has, through `DoubleTapToWake` in `felix.yaml`
- [ ] Double tap to turn the screen off: empty area of the lock screen

## Next time sensorfw is built

- [ ] Double tap to wake: listen to `com.google.sensor.touch_gesture` and `com.google.sensor.single_touch` with the screen off. First a test version that only logs, folded and open

## Next time the oFono plugin is built

- [ ] Replace our `0002` by the upstream change (PR #70); `0003` is in upstream 1.1.39

## Before updating to Ubuntu Touch 24.04-2.3

- [ ] Compare the files we replaced: repowerd, lomiri-push-service, bluebinder, sensorfw, ofono-binder-plugin, qtmir
