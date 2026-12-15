#!/usr/bin/env python3
"""Build the payload of RILC_REQ_AIMS_ADD_PDN_INFO (msg 105) for felix-ims-probe.

Byte layout copied from ShannonIms RilReqAddPdnInfo.getBytes() (Pixel Fold,
CP1A.260505.005), with the values RegistrationAdaptor.sendAddPdnInfo() uses for
a new IMS PDN on LTE (cellular transport):

    pdnType 2 (APN_IMS category), ipType (1 v4, 2 v6, 3 both), hdInternet 17,
    operatorId 0, regStyle 0, pdnNew 1, autoconfig 0/0, offeringType,
    regType 0, initType 0, imsNetType 1 (WWAN), P-CSCF lists, DNS, then the
    fixed zero blocks and the SIP-delegate TLV (the app writes the whole
    500-byte buffer after the 2-byte length 12).

Usage: felix-ims-pdn-payload.py <ims-ipv4> <pcscf4[,pcscf4...]> [offering]
  offering = Shannon feature-tag bits (conn/rule/FeatureTagBase): 1 voice,
             2 SMS, 4 RCS, 8 video, 16 RTT, 32 cellular, 64 Wi-Fi, 512 MWI;
             default 35 (voice + SMS + cellular, as the app sends on LTE)
Prints the payload as hex, for: felix-ims-probe 105:<hex>
"""
import ipaddress
import struct
import sys


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    ip4 = ipaddress.IPv4Address(sys.argv[1]).packed
    pcscf4 = [ipaddress.IPv4Address(a).packed for a in sys.argv[2].split(",") if a][:8]
    offering = int(sys.argv[3], 0) if len(sys.argv) > 3 else 35

    b = bytearray()
    b += bytes([2, 1])                      # pdnType APN_IMS, ipType IPv4
    b += ip4 + bytes(16)                    # IMS PDN IPv4, IPv6 (none)
    b += bytes([17, 0, 0, 1, 0, 0])         # hdInternet, operatorId, regStyle, pdnNew, volte/rcs autoconfig
    b += struct.pack("<H", offering)        # offeringType
    b += bytes([0, 0, 1])                   # regType, initType, imsNetType WWAN
    b += bytes(6)                           # Wi-Fi MAC
    b += bytes([len(pcscf4)]) + b"".join(pcscf4)
    b += bytes([0])                         # no IPv6 P-CSCF
    b += bytes(4 + 16 + 4 + 16)             # DNS v4/v6 primary, v4/v6 secondary
    b += bytes(23)                          # Wi-Fi only block (zeros on cellular)
    b += struct.pack("<i", 0)               # remaining emergency reg timer
    b += bytes(10)                          # Wi-Fi only block (zeros on cellular)
    b += struct.pack("<iHi", 0, 0, 0)       # RCS mask, vendor mask, ext RCS mask
    b += bytes([0]) + bytes(32)             # VoWiFi MDN E911 AID (empty)
    b += struct.pack("<H", 12)              # additional field length
    extra = struct.pack("<HHQ", 1, 8, 0)    # SIP delegate capability TLV
    b += extra + bytes(500 - len(extra))    # the app sends the whole 500-byte buffer
    print(b.hex())


if __name__ == "__main__":
    main()
