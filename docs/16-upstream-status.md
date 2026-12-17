# Upstream status: what is done and where it could go

One list of every change made for this port to other projects' code, so that
nothing gets lost and it is clear what can be proposed, and to whom.
Last checked against the two repositories on 2026-12-17.

**Before proposing anything:**

- Everything here was written with AI help (Claude). Say so in the merge request.
- UBports currently does not merge AI-generated contributions. One merge request
  was blocked for that reason and closed; the three below stay open until the
  maintainers answer. Keep new patches here and do not open more merge requests
  there until that changes. Other projects have their own rules: read them first.
- Check that the bug still exists in the project's current code, rebase, build
  and test again. The patches here are against the versions that Ubuntu Touch
  24.04-2.x ships.
- One fix per merge request, the bug fixes without the felix-specific parts.

## 1. Already proposed

| Project | Change | Link | State |
|---|---|---|---|
| Halium kernel `android14-6.1-halium` | Bluetooth: no suspend notifier for vhci, so the device can suspend | [MR !12](https://gitlab.com/ubports/porting/community-ports/android12/generic/kernel-android-common/-/merge_requests/12) | open, waiting for an answer (2026-12-17) |
| `qtubuntu-camera` | Optional capture orientation per camera (`tools/qtubuntu-camera/0001`) | [MR !33](https://gitlab.com/ubports/development/core/hybris-support/qtubuntu-camera/-/merge_requests/33) | open, waiting for an answer (2026-12-17) |
| Lomiri | Launcher keeps pinned apps when the application manager is set again (`tools/lomiri-launcher/0001`) | [MR !374](https://gitlab.com/ubports/development/core/lomiri/-/merge_requests/374) | open, waiting for an answer (2026-12-17) |
| `lomiri-indicator-network` | Modems share index -1 and overwrite each other's icon | [Issue #122](https://gitlab.com/ubports/development/core/lomiri-indicator-network/-/work_items/122) | reported, no patch |
| Waydroid | Findings on Halium 16 hosts | [waydroid#1571](https://github.com/waydroid/waydroid/issues/1571) | reported |

## 2. Useful to other devices, not proposed yet

| Project | Change | Patch | In use on the phone |
|---|---|---|---|
| `biometryd` (UBports) | Fingerprint on devices that only have the AIDL HAL (most Android 12+ ones) | `tools/biometry-fp-aidl/` | yes |
| `lomiri-push-service` (UBports) | No TCP keepalive every 15 s: it woke the phone all the time. The server needs the same change | `tools/lomiri-push-build/` | yes (client) |
| Mir, UBports' version | No abort when placing a window that is no longer maximized; move windows off unused outputs; skip unused outputs in the cache | `tools/mir/0001`, `0002`, `0004` | yes |
| Lomiri | Greeter keeps the lock state across a screen switch | `tools/lomiri-greeter/0001` | yes |
| Lomiri | Hide the launcher when a window arrives after a screen switch; start a new screen in the right orientation; no rotation animation on a switch | `tools/lomiri-shell/0001`, `0002`, `0005` | yes |
| Lomiri | Tap on the lock-screen circle and automatic change (design choice, ask first) | `tools/lomiri-shell/0004` | yes |
| `sensorfw` | Choose the sensor of a type by name | `tools/sensorfw/0001` | yes |
| `qtmir` | Log errors when a display configuration is refused | `tools/qtmir-build/patches/0004` | yes |
| camera app | Select the camera again after a screen switch | `tools/camera-app/0001` | yes |
| Halium `libsysutils` | `vold`/`netd` no longer wake up for udev's copies of kernel events | `tools/halium-libsysutils/0001` | yes |
| WayDroid-ATV `frameworks/native` | Host binder thread pool for callbacks: makes the camera work in Waydroid | `tools/waydroid-a16/felix-patches/frameworks_native/0003` | yes |
| WayDroid-ATV `frameworks/av` | Do not read the host's codec lists (no video decoder at all) | `.../frameworks_av/0001` | yes |
| WayDroid-ATV `stagefright-plugins` | Do not offer the FFmpeg AV1 and AAC decoders on arm64. A better fix would be FFmpeg with libdav1d | `.../external_stagefright-plugins/0001` | yes, tested through the overlay |
| WayDroid-ATV `frameworks/base` | Ignore the host's USB state | `.../frameworks_base/0001` | yes |
| WayDroid-ATV `frameworks/waydroid` | Window stuck on an app opened from a notification; empty notification bubbles | `.../frameworks_waydroid/0001`–`0003` | yes |
| WayDroid-ATV `hardware/waydroid` | Window geometry stays at the display size after fold or rotation | `.../hardware_waydroid/0001` | yes |
| WayDroid-ATV `vendor/waydroid/init` | Keep the `/dev/host_*` bind mounts | `.../vendor_waydroid_init/0001` | yes |
| `lpac` | eSIM over the AIDL radio HAL | `tools/lpac/` | yes |

## 3. Already fixed upstream: ours can go after an update

| Project | Ours | Upstream |
|---|---|---|
| `ofono-binder-plugin` | `tools/ofono-binder-build/patches/0002` (no indications with the display off) | PR #70, in Ubuntu Touch 24.04-2.3 |
| `ofono-binder-plugin` | `patches/0003` (match-all rule for the internet PDN) | `0aa8511`, in 1.1.39 |
| BlueZ `obexd` | `tools/obexd/0001` (contacts to car kits) | fixed in current BlueZ; UBports could backport it to 5.85 |
| `repowerd` | `tools/repowerd-build/` (display state, Wi-Fi suspend mode) | upstream commits, only built for 24.04-2.x; compare with 24.04-2.3 |
| `qtmir` | `tools/qtmir-build/patches/0002` (native orientation) | backport of `545a218`, plus a felix part |
| `libgbinder-radio` | `tools/gbinder-radio/0001` | Steffen Deusch's patch, not ours |
| libbinder | `tools/waydroid-a16/felix-patches/frameworks_native/0001`, `0002` | by Steffen Deusch and others, not ours |

Ubuntu Touch 24.04-2.3 replaces several of these files. Compare them one by one
before updating the phone.

## 4. Only for felix, or not ready

| Project | Change | Patch | What is missing |
|---|---|---|---|
| `qtmir` | Two panels, live switch on fold and unfold | `tools/qtmir-build/patches/0001`, `0003`, `0005`–`0010` | a generic design for foldables; talk to the maintainers first |
| `sensorfw` | Switch sensors on fold | `tools/sensorfw/0002` | as above |
| `sensorfw` | Double tap to wake through the sensor hub, for phones whose touch driver has no gesture switch (Tensor Pixels); repowerd and System Settings already have their side | `tools/sensorfw/0003` | as above; tuning not finished |
| `qtubuntu-camera` | Mirror per sensor | `tools/qtubuntu-camera/0002` | depends on !33 |
| `bluebinder` | Call audio over PCM | `tools/bluebinder/0001` | an option instead of a fixed value |
| `ofono-binder-plugin` | IMS data profile | `patches/0001` | tests on other modems |
| oFono extension | `tools/ofono-ext-shannon/` | — | test version, see its README |
| KeyMint shared secret | `tools/shared-secret/` | — | a generic place in Halium, useful to other Tensor ports |
| `lsc-spinner`, Lomiri notifications | Looks | `tools/lsc-spinner/0001`, `tools/lomiri-shell/0003` | personal taste, not meant for upstream |

## Keeping this list

With every new patch: add a line here in the same commit. With every merge
request or answer: update its state and the date at the top.
