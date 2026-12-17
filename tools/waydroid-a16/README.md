# Waydroid images for a Halium 16 host (Android 16)

Builds Waydroid `system.img` and `vendor.img` from the
[WayDroid-ATV](https://github.com/WayDroid-ATV) `lineage-23.2` manifests
(LineageOS 23.2 / Android 16, `lineage_waydroid_arm64-bp4a-userdebug`) for an
Ubuntu Touch device on Halium 16, here the Pixel Fold (felix).

- `Dockerfile`, `build.sh` — Ubuntu 22.04 build environment; `sh build.sh sync`
  then `sh build.sh build` (the source tree goes to `./src`, images to
  `./images`). The first build takes several hours.
- `inner.sh` — runs inside the container: `repo sync`, Waydroid patches (once,
  on a clean tree), the felix patches, `make systemimage vendorimage` with
  `TARGET_USE_MESA=false` (the host's GPU stack is used).
- `felix-patches/<project path with / as _>/` — applied on top:
  - `frameworks/native`: re-apply libbinder's host-AIDL passthrough
    (`/dev/host_binder`), which WayDroid-ATV reverted; a Halium host serves
    the gralloc allocator and camera provider as AIDL services; and start a
    host binder thread pool the first time a process sends a binder object to
    a host service (`0003`): the camera provider calls back
    (ICameraProviderCallback, ICameraDeviceCallback) over `/dev/host_binder`,
    and without a thread reading them Waydroid's cameraserver deadlocked or
    `openSession` failed with `Broken pipe`. With it the camera works in
    Waydroid (switched with Ubuntu Touch by google-felix
    `felix-waydroid-camera-follow`, since the provider serves one camera
    service at a time);
  - `vendor/waydroid/init`: `waydroid-preinit` keeps the `/dev/host_*` bind
    mounts (a `mknod` copy of a binderfs node can't be opened).
  - `frameworks/waydroid`: `WayDroidService.showApp()` keeps the full UI when
    it is already open: tapping a Waydroid notification in Lomiri switched to
    per-app mode, and Home/Recents then left the window stuck on the app
    (`syncActiveApps()` ignores the hidden launcher); and when the launcher
    comes to the front of a per-app window (Home/Recents in an app opened
    from a notification while Waydroid was closed), switch to the full UI
    (`0002`, not within 3 s of `showApp()`); and forward no group summaries
    and read spannable titles/texts (`0003`): opening a WhatsApp chat gave
    empty (black) bubbles in Lomiri;
  - `frameworks/base`: `UsbDeviceManager` ignores the host's USB state
    (reports `DISCONNECTED` unless `persist.waydroid.usb_state_from_host=true`):
    the USB port belongs to the host (adb, USB networking), and Android Auto
    took every plug/unplug of the host's cable for the car's cable and ended a
    wireless session. Charging is still reported by the battery service.
  - `frameworks/av`: the media codecs XML parser no longer reads the host's
    `/odm_extra/etc` and `/vendor_extra/etc` before Waydroid's own `/vendor/etc`.
    The host's lists (`c2.exynos.*`, a codec service Waydroid cannot reach
    here) were found first, Waydroid's `media_codecs.xml` with the FFmpeg and
    AOSP software codecs was never read, and there was no video decoder at all:
    apps that use MediaCodec (WhatsApp) played videos with sound only, while
    Chrome/YouTube (own decoders) worked.
  - `external/stagefright-plugins`: the FFmpeg AV1 and AAC decoders are no
    longer offered. FFmpeg is built without libdav1d and its own AV1 decoder
    needs hardware; its AAC decoder lacks part of xHE-AAC. Facebook videos had
    sound only, or sound that stopped. Applications now get H.264/VP9 and
    Android's own AAC decoder.
- `install-to-phone.sh` — copies the images to the phone.

First installation only: put the images where Waydroid treats them as
preinstalled (`init -i <dir>` would download over them):

    sudo ln -sfn /home/phablet/waydroid-images /etc/waydroid-extra/images
    sudo waydroid init -f

Sound also needs PulseAudio to accept the Android audio service on its socket
(google-felix: `pulseaudio.service.d/zz-felix-waydroid.conf`).

## Updating the image, step by step

Follow this list every time. Directories on the PC: the build happens in
`~/dev/waydroid-a16`, this directory of the repository is the published copy.

### 1. Before the build (PC)

The patches must be the same in both places:

    diff -r ~/dev/waydroid-a16/felix-patches ~/dev/ubuntu-touch-pixel-fold/tools/waydroid-a16/felix-patches

Known difference: in the build directory `hardware_waydroid` has an extra debug
patch (`0001-hwcomposer-log-toplevel-configures`), so the window geometry patch
is `0002` there and `0001` here.

A new patch goes to `felix-patches/<project path with / as _>/` and is applied
by the next build. A patch that was already applied is **not** applied again
when its file changes (marks in `src/.felix-applied/`). To start from clean
sources, for example after changing a patch or after `build.sh sync`:

    rm ~/dev/waydroid-a16/src/.waydroid-patches-applied

The next build then resets every project and applies all patches again.

### 2. Build (PC)

    cd ~/dev/waydroid-a16
    ./build.sh build 2>&1 | tee build-$(date +%F).log
    grep 'felix: applying' build-$(date +%F).log    # each new patch must be listed

`./build.sh build-public` makes the image for the public download (without
Google apps) in `images-public/`.

### 3. Stop Waydroid and keep the old images (phone)

    sudo waydroid session stop; sudo systemctl stop waydroid-container
    df -h ~                                         # room for one more copy?
    cp -a ~/waydroid-images ~/waydroid-images.$(date +%F)

### 4. Copy the new images (PC)

    sh install-to-phone.sh

Always copy both files: some patches are in `system.img`, others in
`vendor.img`. No `waydroid init` is needed for an update; `init -f` resets the
configuration.

### 5. Remove temporary fixes that are now in the image (phone)

Files in `/var/lib/waydroid/overlay/` hide the same files of the image, so a
fix tested there has to go once the image has it:

| File below `/var/lib/waydroid/overlay/` | Remove when the image has |
|---|---|
| `vendor/etc/media_codecs_ffmpeg_c2.xml` | `external_stagefright-plugins/0001` |

    sudo rm -f /var/lib/waydroid/overlay/vendor/etc/media_codecs_ffmpeg_c2.xml

Leave everything else there alone (Magisk may use it). Add a line to this
table whenever a fix is tested through the overlay.

### 6. Start and check (phone)

    sudo systemctl start waydroid-container

Open Waydroid from its icon, then:

    sha256sum ~/waydroid-images/*.img               # must equal images/SHA256SUMS on the PC
    sudo waydroid shell -- dumpsys media.player | grep -oE 'c2\.(ffmpeg|android)\.(aac|av1|h264)\.decoder' | sort -u

(`ro.vendor.build.date` does not help: it can keep the date of an older build.)
The second command must list only `c2.android.aac.decoder` and
`c2.ffmpeg.h264.decoder`. Then try:

- [ ] a Facebook and a WhatsApp video: picture and sound
- [ ] the camera, in Waydroid and in Ubuntu Touch
- [ ] a notification opens its application, Home and Recents still work
- [ ] Magisk and its modules, if used
- [ ] Android Auto, if used

### 7. Going back (phone)

    sudo waydroid session stop; sudo systemctl stop waydroid-container
    cp ~/waydroid-images.<date>/*.img ~/waydroid-images/
    sudo systemctl start waydroid-container

If step 5 removed a file that the old image still needs, put it back.

### 8. Afterwards (PC)

Commit new patches and this README, and update the table below.

| Patch | In the image on the test phone |
|---|---|
| `external_stagefright-plugins/0001` (AV1, AAC) | no, through the overlay since 2026-12-17 |
| all others | yes, since 2026-12-11 |
