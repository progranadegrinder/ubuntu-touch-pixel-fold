#!/usr/bin/env python3
"""Tiny packet counter for one interface (no tcpdump needed).

Usage: sudo python3 felix-net-sniff.py wlan0 120
Captures for N seconds, then prints the top flows: protocol, direction,
local port, remote address:port, packet count and bytes.
"""
import collections
import socket
import struct
import sys
import time

iface = sys.argv[1] if len(sys.argv) > 1 else "wlan0"
secs = float(sys.argv[2]) if len(sys.argv) > 2 else 120

ETH_P_ALL = 0x0003
s = socket.socket(socket.AF_PACKET, socket.SOCK_RAW, socket.htons(ETH_P_ALL))
s.bind((iface, 0))
s.settimeout(1.0)

PROTO = {1: "ICMP", 6: "TCP", 17: "UDP", 58: "ICMP6"}
flows = collections.Counter()
sizes = collections.Counter()
end = time.time() + secs

while time.time() < end:
    try:
        pkt, addr = s.recvfrom(65535)
    except socket.timeout:
        continue
    outgoing = addr[2] == socket.PACKET_OUTGOING
    direction = "out" if outgoing else "in "
    ethertype = struct.unpack("!H", pkt[12:14])[0]
    if ethertype == 0x0800:
        ihl = (pkt[14] & 0x0F) * 4
        proto = pkt[23]
        src = socket.inet_ntoa(pkt[26:30])
        dst = socket.inet_ntoa(pkt[30:34])
        l4 = 14 + ihl
    elif ethertype == 0x86DD:
        proto = pkt[20]
        src = socket.inet_ntop(socket.AF_INET6, pkt[22:38])
        dst = socket.inet_ntop(socket.AF_INET6, pkt[38:54])
        l4 = 54
    elif ethertype == 0x0806:
        key = ("ARP", direction, "", "")
        flows[key] += 1
        sizes[key] += len(pkt)
        continue
    else:
        key = ("eth 0x%04x" % ethertype, direction, "", "")
        flows[key] += 1
        sizes[key] += len(pkt)
        continue

    remote = dst if outgoing else src
    lport = rport = ""
    if proto in (6, 17) and len(pkt) >= l4 + 4:
        sport, dport = struct.unpack("!HH", pkt[l4:l4 + 4])
        lport, rport = (sport, dport) if outgoing else (dport, sport)
    elif proto in (1, 58) and len(pkt) > l4:
        rport = "type %d" % pkt[l4]
    key = (PROTO.get(proto, str(proto)), direction, lport, "%s:%s" % (remote, rport))
    flows[key] += 1
    sizes[key] += len(pkt)

print("%6s %8s  %-6s %-4s %-6s %s" % ("pkts", "bytes", "proto", "dir", "lport", "remote"))
for key, n in flows.most_common(25):
    proto, direction, lport, remote = key
    print("%6d %8d  %-6s %-4s %-6s %s" % (n, sizes[key], proto, direction, lport, remote))
