# repowerd build (felix)

Builds repowerd for arm64 with one extra upstream commit:

- `b30ccbc3` "adapters/usc: Add getDisplayPowerState dbus method" (Marius Gripsgard),
  plus `display_power_state{1}` initialised in `unity_screen_service.h`.

Why: the UBports libmce-glib (repowerd stub) calls
`com.canonical.Unity.Screen.getDisplayPowerState`. Without it, ofono-binder-plugin
never learns that the display is off, never sends the screen-off indication filter
to the modem, and the modem (IRQ 418 `cp2ap_wakeup`) wakes the CPU every ~5 s.

```
cd ~/dev/ubports-refs/repowerd && git cherry-pick b30ccbc3
./build-repowerd.sh ~/dev/ubports-refs/repowerd
```

Result: `build-felix/install/usr/sbin/repowerd` (install with `install -m 755`).
