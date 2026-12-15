# ofono-ext-shannon

Extension for [ofono-binder-plugin](https://github.com/mer-hybris/ofono-binder-plugin)
that makes oFono use the IMS stack of Samsung Shannon modems (Tensor Pixels).
Protocol and test results: [docs/15-volte-shannon-ims.md](../../docs/15-volte-shannon-ims.md).

**Test version.** It registers to IMS and handles incoming and outgoing calls,
DTMF and incoming SMS. Outgoing SMS take oFono's normal path. Not supported yet:
answering a second call, hold, handover to 2G during a call. Reboot the phone
after installing; the last state of the switch is kept.

```
./build.sh                                     # laptop, Docker
adb shell mkdir -p /home/phablet/ims-ext
adb push out/shannonext.so install.sh felix-ims-ctl /home/phablet/ims-ext/
sudo sh /home/phablet/ims-ext/install.sh       # phone, then reboot
sudo felix-ims-ctl on | off | status | log
sudo sh /home/phablet/ims-ext/install.sh remove
```

It also needs the patched `binderplugin.so` from
[ofono-binder-build](../ofono-binder-build) with `OFONO_BINDER_MATCH_ALL=1`;
without it the IMS data connection does not come up.

## Source

| File | |
|---|---|
| `shannon_plugin.c` | oFono plugin, `extPlugin = shannon:...` parameters |
| `shannon_ims.c` | registration state machine (`BinderExtIms`) |
| `shannon_call.c` | calls and DTMF (`BinderExtCall`) |
| `shannon_sms.c` | incoming SMS and their acknowledgement (`BinderExtSms`) |
| `shannon_pdn.c` | brings up oFono's `ims` context, reads address and P-CSCF |
| `shannon_client.c` | HIDL client of `IOemSlsiRadioExternal` |
| `shannon_msg.c` | message payloads |
| `test/` | state machine and D-Bus tests with a fake modem and a fake oFono |

Numbers with fewer than 7 digits, which includes the emergency numbers, are
never dialed over IMS: they take oFono's normal path, as without the extension.
The same happens for 60 seconds after an IMS call that failed before ringing.

## Keeping the registration

After flight mode the modem needs minutes to notice that the IMS connection is
gone. The extension therefore watches oFono and stops the modem's IMS stack
when the phone goes offline, the `ims` context goes down or gets another
address, the modem can't register again within 30 s, or a call fails in an
unusual way. Calls then take the normal path (2G at MEO). It registers again
5 s after LTE or 5G is back; if that fails, it waits 10 s, 20 s, ... up to
10 min. On 2G or 3G no call is dialed over IMS.

## Switch in the settings

System Settings > Cellular > Carrier & APN > 4G calling (VoLTE). `install.sh`
adds `OfonoImplementsIms: "true"` to the deviceinfo file, which makes the
switch visible. It sets oFono's `Registration` property to `auto` or
`disabled`, which oFono stores per SIM: VoLTE starts after a reboot if it was on.
The default is on. `felix-ims-ctl on | off` does the same.

For experiments, `extPlugin = shannon:flag=/run/ofono-ims` refuses to register
by itself until that file exists or the switch is used.
