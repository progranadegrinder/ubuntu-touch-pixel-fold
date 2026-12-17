# Pixel Fold native refresh rates

Source integration for felix on the Ubuntu Touch 24.04-2.x arm64 port with Halium 16. Use this repository plus the public sources below. The two Mir patches are complete alternatives. The Phase 3 build uses v5. v4 supplies the original persistent baseline and rollback target.

## Prepare source trees

Set PORT to the absolute path of this device repository, and build in a separate directory. The helper checks the complete series in a temporary Git index before applying it. Add --check for offline verification. Keep Git line endings set to LF.

```sh
D="$PORT/tools/display-120hz"
git clone https://github.com/libhybris/libhybris libhybris
git -C libhybris checkout --detach 7079712
git clone https://gitlab.com/ubports/development/core/hybris-support/mir-android2-platform mir-v4
git -C mir-v4 checkout --detach 72f96d2
git -C mir-v4 worktree add --detach ../mir-v5 72f96d2
git clone https://gitlab.com/ubports/development/core/qtubuntu qtubuntu
git -C qtubuntu checkout --detach b4f0209
git clone https://gitlab.com/ubports/development/core/qtmir qtmir
git -C qtmir checkout --detach 59ab057
git clone --depth 1 -b v5.15.13-lts-lgpl https://github.com/qt/qtdeclarative qtquick
for component in libhybris mir-v4 mir-v5 qtubuntu qtmir qtquick; do
    python3 "$D/prepare.py" "$component" "$component" || exit 1
done
```

The HWC2 patch supplies both the Android composer compatibility layer and the Ubuntu C bridge. The Mir patches enumerate the reported configurations, preserve their IDs, dispatch the selected mode and prefer the fastest mode at the active resolution. v5 additionally reads the saved rate before session startup. Its default /home/phablet/.config/felix-refresh-rate belongs to this device integration. QtUbuntu reads the rate already cached from Mir through QPlatformScreen::refreshRate() for both Qt versions. QtMir applies the preference after panel switches and defers it while asleep. The Qt Quick patches handle animation timing and early render-thread swaps separately.

## Build and collect artifacts

Use the device port's Android product build environment and an arm64 Noble build root with the matching UBports 24.04-2.x packages, development headers and deb-src repositories. Install build-essential, devscripts, debhelper, equivs, pkg-config, autotools, CMake and Ninja. Use the build dependencies in each source tree's debian/control (for example, mk-build-deps -ir in a disposable build root). Qt Quick requires matching 5.15.13 QtBase private headers and qmake. The Linux and Android libraries use different C libraries and toolchains.

1. In the configured felix Android build tree use the patched libhybris checkout in place of the tree's libhybris source for compat/hwc2/Android.mk. With the port's normal product selected via envsetup and lunch, build `m libhwc2_compat_layer`. Collect the installed arm64 libhwc2_compat_layer.so. For independent Composer queries, the optional probes/Android.bp and main.cpp define the felix_hwc_probe target for the Android build.
2. In the arm64 Ubuntu build root use the same patched source for the Linux side. In libhybris/hybris run `./autogen.sh --prefix=/usr --libdir=/usr/lib/aarch64-linux-gnu --with-android-headers="$ANDROID_HEADERS"` using the port's Android headers (including hardware/hwcomposer2.h). Build with make. Collect hwc2/.libs/libhwc2.so.1.0.0. Stage the patched hybris/include/hybris/hwc2 header and matching bridge library in the Mir build sysroot so both compile-time declarations and linker inputs agree. Verify the new get_configs and set_active_config symbols with readelf -Ws.
3. Build mir-v4 and mir-v5 separately in that build root. Run `dpkg-buildpackage -b -uc -us` in each source tree with the Mir 1 and patched libhybris development packages installed. The module build target is lib/server-modules/graphics-android2.so.16. Run mir_unit_tests_android2 including HwcConfiguration and DisplayConfigurationModeIndex. Save the two modules as graphics-android2.v4.so.16 and graphics-android2.v5.so.16.
4. Run `dpkg-buildpackage -b -uc -us` in qtubuntu. debian/rules builds Qt 5 with qmake and Qt 6 with CMake, with PLATFORM_API_TOUCH enabled in both. Extract the two architecture-specific libqpa-ubuntumirclient.so plugins from the qtubuntu-android and qtubuntu-qt6 packages. Save as libqpa-ubuntumirclient.refresh-fix.so and libqpa-ubuntumirclient-qt6.refresh-fix.so respectively.
5. Use `"$PORT/tools/qtmir-build/build-qtmir.sh" "$PWD/qtmir"` for the Mir 1 / Qt 5 variant with patches 0001 through 0011 already applied. Copy the built libqt5mir1server.so.1 target as libqt5mir1server.toggle.so.1. For Qt Quick, build the patched qtquick source using the Qt 5.15.13 arm64 kit (`mkdir quick-build && cd quick-build && QT_SELECT=5 qmake ../qtquick/qtdeclarative.pro && make -j"$(nproc)"`). Collect the built libQt5Quick.so.5.15.13 as libQt5Quick.dynamic.so.5.15.13. A matching distro package rebuild may also be used.
6. Start with the existing felix Lomiri image QML including the port's shell patches through 0005. In a writable copy of its filesystem tree run `git apply --check "$PORT/tools/lomiri-shell/0006-shell-hide-during-fold-orientation-settle.patch"`, then repeat without --check. Collect usr/share/lomiri/OrientedShell.qml and usr/share/lomiri/Rotation/RotationStates.qml under their original basenames. Include the supplied felix-refresh-rate script.

## Install and recover

The five persistent install, restore and uninstall scripts retain the checkpoint behavior. For an independently rebuilt stack, gather all eleven named outputs above into one build-host directory. Run `python3 "$D/package-installers.py" artifacts local-installers`. Review the local SHA256SUMS, toolchain provenance, ELF architecture and linked libraries. The generated copies retain content verification and use your build hashes. The files in evidence/*.sha256 are historical manifests for the original checkpoint directories. Build IDs, compiler revisions and line endings affect hashes.

On the matching port, stage libhwc2.so.1.0.0 and libhwc2_compat_layer.so in /tmp and the other named artifacts in /home/phablet. Use the generated v4 installer first from an authenticated root shell. It installs the systemd unit and seven overrides. Establish the v4 baseline before running the generated v5 installer against it. v5 saves a v4 backup, stages nine bind mounts plus the CLI and enables the unit before LightDM. Inspect **all** hashes and unit ordering before reboot. Keep a separate recovery path available. The multi-file activation can be interrupted between moves. A matching build set must be used for both stages.

As the session user, run `bash /home/phablet/felix-refresh-rate 60` or `120` or `status`. Use panel sysfs with power state, active Mir modes and direct Composer queries to verify hardware behavior. The historical CLI labels config IDs from a fixed sysfs mapping. Those labels alone cannot verify HWC readback.

For v4 recovery, run restore-persistent-display-v4.sh as root with the verified backup present and reboot. To disable the v5 overlays for the next boot run uninstall-persistent-display-120hz-v5.sh and reboot. Its default preserves the backup. The original v4 uninstaller uses stock hashes and the original phablet runtime UID. Verify the target image before using that path.

## Evidence and remaining validation

The previous physical tests reported native 120 Hz on both panels, smooth graphical cold start, fold/unfold and suspend/resume at both rates, corrected orientation, touchscreen, fingerprint unlock and PIN keyboard. evidence/cold-start-verification.txt records both Mir layers and sysfs. evidence/phase3-quant-verification.txt records one live cover-panel 120 ? 60 ? 120 run. Seconds 6?9 held 60 FPS at 16.60?16.72 ms, seconds 11?14 held 120 FPS at 8.32?8.34 ms, and second 16 was idle. The animation cycles in seconds 6?14 took 995?1004 ms. Lomiri retained PID 32872. This addresses the earlier reported ~117 FPS at 60 Hz. The included animated-frame-meter.qml is a basic frame counter. The Phase 3 trace is the retained measurement from the quantitative harness.

The coordinated persistent installer came after the Phase 3 run. Full reboot, independent source rebuild and deployment of this PR remain to be validated. Screen power transitions flickered briefly at both rates. The cause remains open. Morph TestUFO reported 60 FPS. Chromium's launcher disables limiting and GPU vsync. Battery impact remains unmeasured and the native Settings selector is unfinished.

## Upstream compatibility

This port pins a matched HWC ABI across the Android library, Ubuntu wrapper and Mir. [libhybris #627](https://github.com/libhybris/libhybris/pull/627) and [Halium #24](https://github.com/Halium/libhybris/pull/24) use a different enumeration and constraints API. [Halium #26](https://github.com/Halium/libhybris/pull/26) uses overlapping symbol names with different arguments and ownership. Substituting one side alone can corrupt calls even when dynamic linking succeeds. Reconcile the complete chain when adopting upstream changes. The device's primary-display assumption, highest-rate policy and user preference path are port-specific. The two standalone port proposals overlap with the shell and QtMir files here. Reconcile those files if either lands first.
