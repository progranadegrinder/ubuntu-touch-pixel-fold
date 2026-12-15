# libsysutils for the Halium container

`dmesg` fills with `NetlinkListener: recvmsg failed (I/O error)`. Android's
`vold` and `netd` listen to all multicast groups of the kernel's device events.
On Ubuntu Touch the host's udev sends a copy of each event to group 2; Android
accepts events from the kernel only, so every copy wakes these services and is
then refused as an error. The patch leaves group 2 and keeps the kernel's own
events (group 1).

**Not tested on the phone yet.**

Build in the waydroid-a16 Android tree (same Android release as the Halium
system image), then take the patch out again, as Waydroid doesn't need it:

```
patch -p1 -d <tree>/src/system/core < 0001-*.patch
m libsysutils        # out/target/product/waydroid_arm64/system/lib64/libsysutils.so
patch -R -p1 -d <tree>/src/system/core < 0001-*.patch
```

Install as `/usr/share/halium-overlay/system/lib64/libsysutils.so` (mode 0644)
and reboot. To undo, delete that file and reboot.
