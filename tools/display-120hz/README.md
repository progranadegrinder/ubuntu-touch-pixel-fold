# Pixel Fold refresh preference

This opt-in patch requires the felix QtMir series through 0010, a Mir Android2
platform that enumerates and dispatches modes, and a matching HWC2 bridge.
Stock single-mode images cannot enable high refresh through this tool alone.

Apply 0001 through 0011 in order with git apply in the QtMir source tree
(tested for patch application on ubports/24.04-2.x at 59ab057). Build using
tools/qtmir-build/build-qtmir.sh as for the existing fold patches. No image
or system service is changed by adding the patch and helper to this repo.

Run felix-refresh-rate as the session user with status, 60, 120 or toggle.
It writes the requested rate atomically to $XDG_CONFIG_HOME/felix-refresh-rate
(default ~/.config/felix-refresh-rate). The helper and session must use the
same location. QTMIR_REFRESH_RATE_PATH overrides it. An absent or invalid
preference selects 120. To undo the selection, restore the previous file
or remove it to return to that default. To remove support, rebuild without
0011 and remove the helper.

The fold watcher polls for preference changes and defers reconfiguration
while the screen is off. Only modes at the current resolution within 2 Hz
of the request qualify. Compare active Mir output and powered panel sysfs
values. A saved preference alone does not confirm a mode switch.

## Previous device run

phase3-quant-verification.txt records a live cover-panel run with the
experimental stack, including separate Qt Quick animation and pacing fixes.
Seconds 6 through 9 show 60 FPS and seconds 11 through 14 show 120 FPS.
The HWC IDs printed by the old helper were inferred from panel rates.
Use the sysfs readings in this trace. Independent HWC confirmation requires
a composer query. The updated helper omits those inferred IDs.

This patch does not change Qt Quick frame pacing, configure system compositor
startup, install overlays or add a Settings UI. The 250 ms polling interval
and power impact need review. Screen on/off flicker was seen at both rates.
