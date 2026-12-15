# felix-ims-probe

First contact with the Shannon IMS interface of the Pixel Fold (felix) modem
from Ubuntu Touch, through the vendor HIDL service Android's ShannonIms uses:
`vendor.samsung_slsi.telephony.hardware.radioExternal@1.0::IOemSlsiRadioExternal/rilExternal`.

It registers response/indication callbacks, sends one raw request, prints the
response and any indications for a few seconds, then unregisters.

Default request: 37 `RILC_REQ_GET_IMS_SUPPORT_SERVICE` (empty payload, read-only).
The response says whether the network offers voice over PS (VoPS), the RAT,
registration state, cell and PLMN.

```
./build.sh                                   # on the laptop (Docker, arm64)
adb push felix-ims-probe felix-ims-pdn-payload.py /tmp/
sudo /tmp/felix-ims-probe                    # on the phone: msg 37, slot 0, 5 s
sudo /tmp/felix-ims-probe [-s slot] [-t seconds] msgId[:hex] [msgId[:hex] ...]
```
Messages are sent in order, 1 s apart; `-t 0` listens until Ctrl+C. The
client always unregisters on exit. With `-i` it also reads messages from stdin
while listening.

`felix-ims-pdn-payload.py <ims-ipv4> <pcscf4,...> [offering]` prints the hex
payload of msg 105 `RILC_REQ_AIMS_ADD_PDN_INFO` (layout from ShannonIms
`RilReqAddPdnInfo`), using the IMS PDN address and P-CSCF list that ofono
reports for the active `ims` context.

`felix-ims-register.py` runs the whole first-registration sequence of
ShannonIms in one go (IMS context, 45, 137, hidden menu 104 in two parts, 105),
decodes the 3012 registration indication and stops the stack at the end:
```
adb push felix-ims-probe felix-ims-register.py /tmp/
sudo python3 /tmp/felix-ims-register.py      # options: --help
```
`--answer 5 --talk 15` answers an incoming IMS call after 5 s and hangs up 15 s
later; `--audio speaker` also routes the call audio (two-way voice works).
`--dial NUMBER` places a call (works). `--log FILE` keeps a copy of the output.
While the modem is registered, ofono cannot take IMS calls; reboot after the test.

Protocol notes and results: [docs/15-volte-shannon-ims.md](../../docs/15-volte-shannon-ims.md).
Only send read-only requests unless you know what the message does.
