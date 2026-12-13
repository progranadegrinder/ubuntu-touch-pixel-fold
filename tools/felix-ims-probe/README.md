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
client always unregisters on exit.

`felix-ims-pdn-payload.py <ims-ipv4> <pcscf4,...> [offering]` prints the hex
payload of msg 105 `RILC_REQ_AIMS_ADD_PDN_INFO` (layout from ShannonIms
`RilReqAddPdnInfo`), using the IMS PDN address and P-CSCF list that ofono
reports for the active `ims` context.

Message ids: `~/dev/felix-ims/rilc-message-ids.tsv`; protocol notes:
`~/dev/felix-ims/NOTES.md`. Only send read-only requests unless you know what
the message does.
