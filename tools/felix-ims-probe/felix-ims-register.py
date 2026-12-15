#!/usr/bin/env python3
"""felix-ims-register - try an IMS (VoLTE) registration on the Pixel Fold modem.

Runs on the phone as root, next to the felix-ims-probe binary. It does what
Android's ShannonIms does for the first registration, in the same order:

  1. brings up the ofono 'ims' context and reads IP, P-CSCF and DNS
  2. 45  SET_VOICE_OPERATION 1
  3. 137 AIMS_STACK_START (SIM ready, stack type = slot + 1)
  4. 104 HIDDEN_MENU part 1 (SIP timers, device names, User-Agent), then
     part 2 (media info, the app's built-in default)
  5. 105 ADD_PDN_INFO with the offering type in the form the app uses
  6. prints 3012 AIMS_REGISTRATION decoded, for --time seconds
     With --answer S, also 48 SET_IMS_REGISTRATION_STATE, then an incoming call
     is answered (101) after S seconds and hung up (102) after --talk seconds
     --dial NUMBER places a call (100) once registered; hangs up after --talk
     seconds, or after 40 s without an answer
     --audio switches PulseAudio to its voice call profile while the call is up
  7. cleanup: 138 STACK_STOP, 45 SET_VOICE_OPERATION 0

ofono cannot answer IMS calls yet: while the modem is registered, incoming
calls may not ring. Reboot the phone after the test.

Usage: sudo ./felix-ims-register.py [--offering N] [--no-hidden-menu]
                                    [--omadm] [--time S] [--raw] [--dry-run]
                                    [--answer S [--talk S] [--audio speaker|earpiece]]
                                    [--dial NUMBER] [--log FILE] [--codec N]
"""
import argparse
import base64
import ipaddress
import os
import re
import signal
import struct
import subprocess
import sys
import threading
import time
import zlib

PROBE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "felix-ims-probe")

# conn/rule/FeatureTagBase; ImsCapability.getBitMask() always adds MOBILE (32)
# on cellular (or WIFI, 64) to the service bits.
VOICE, SMS, MOBILE = 1, 2, 32
DEFAULT_OFFERING = VOICE | SMS | MOBILE

REG_STATE = {1: "VOLTE NOT REGISTERED", 2: "VOLTE REGISTERED",
             3: "VOLTE LIMITED REGISTERED", 4: "E911 NOT REGISTERED",
             5: "E911 REGISTERED", 6: "RCS NOT REGISTERED",
             7: "RCS REGISTERED", 8: "E911 PSEUDO REGISTERED"}

CALL_STATE = {0: "ACTIVE", 1: "HOLDING", 2: "DIALING", 3: "ALERTING", 4: "INCOMING",
              5: "WAITING", 6: "RELEASED", 7: "HELD BY MO", 8: "HELD BY MT"}
RAW = False     # --raw: print numbers and the hex of 3010/3011/3012

# Default media info of RegistrationAdaptor.sendHiddenMenu() (876 bytes,
# starts with tag 771 SET_VT_MEDIA_INFO), zlib + base64.
MEDIA_INFO = zlib.decompress(base64.b64decode(
    "eNpjZmY+wMwAB4xAnDwhnpFBDMiQA4k8YGxgYpA74ARiRxl4O3qUZruUe/um6yT6mribpNva"
    "MhAHRBmGPgCFjhIodIRRQgcM3BhGOgCFTiYodCQwQ4dyEOjo6uuYpq/vGO4IBL4o2COz3Auf"
    "XgWQ/nRXJ6x6Cx29nR0twjMNsi1cSzMdsenXAOIgRw/HqKxy94psR1tS3c4DCh12BgDGfioQ"
))


def item_int(tag, value):
    return struct.pack("<Hi", tag, value)


def item_str(tag, value):
    return struct.pack("<H", tag) + value.encode() + b"##"


def hidden_menu(more, data):
    return struct.pack("<BH", more, len(data)) + data


def hidden_menu_part1(manufacturer="Google", model="PixelFold",
                      build="CP1A.260505.005", name="SH000000", osver="16", codec=None):
    ua = f"{manufacturer}_{model}_Android {osver}_{build}"
    data = b"".join(item_int(t, 30) for t in (523, 527, 529, 531, 533))
    data += item_str(772, manufacturer) + item_str(773, model)
    data += item_str(774, build) + item_str(775, name) + item_str(776, osver)
    data += item_str(519, ua)
    # 1045 = 1: MEO policy GEOLOCATION_PIDF_FOR_VOLTE_EMERGENCY_CALL
    for tag, val in ((1044, 1), (1045, 1), (1080, 0), (1081, 0), (1082, 0), (1084, 0)):
        data += item_int(tag, val)
    if codec is not None:
        data += item_int(258, codec)    # AIMS_PREF_AUDIO_CODEC_VAL
    return hidden_menu(1, data)


def add_pdn(ip4, ip6, pcscf4, pcscf6, dns4, dns6, offering):
    def v4(a):
        return ipaddress.IPv4Address(a).packed if a else bytes(4)

    def v6(a):
        return ipaddress.IPv6Address(a).packed if a else bytes(16)

    dns4, dns6 = (list(dns4) + ["", ""])[:2], (list(dns6) + ["", ""])[:2]
    b = bytes([2, (1 if ip4 else 0) | (2 if ip6 else 0)]) + v4(ip4) + v6(ip6)
    b += bytes([17, 0, 0, 1, 0, 0])      # hdInternet, operatorId, regStyle, pdnNew, autoconfig x2
    b += struct.pack("<H", offering)
    b += bytes([0, 0, 1]) + bytes(6)     # regType, initType, imsNetType WWAN; Wi-Fi MAC
    b += bytes([len(pcscf4[:8])]) + b"".join(v4(a) for a in pcscf4[:8])
    b += bytes([len(pcscf6[:8])]) + b"".join(v6(a) for a in pcscf6[:8])
    b += v4(dns4[0]) + v6(dns6[0]) + v4(dns4[1]) + v6(dns6[1])
    b += bytes(23) + bytes(4) + bytes(10)  # Wi-Fi block, emergency timer, Wi-Fi block
    b += bytes(10) + bytes(33)             # RCS/vendor masks; E911 AID length + 32
    b += struct.pack("<H", 12) + struct.pack("<HHQ", 1, 8, 0) + bytes(488)
    return b


def dial(number):
    """RilReqDial: normal voice call, CLIR default, no emergency category."""
    n = number.encode()
    b = struct.pack("<HBH", 1, 0, len(n)) + n.ljust(513, b"\0")
    b += bytes(3) + bytes([0, 0, 0, 0])     # CUG x3, TTY, ecc category, USSD language, USSD length
    b += bytes(4) + bytes(3) + bytes(140)   # video port, dialog id; pulled call, eCall variant, MSD length; MSD
    return b + bytes(3) + bytes(4)          # geolocation, 0, eCall UI; emergency URN length


def ims_context():
    import dbus
    bus = dbus.SystemBus()
    cm = dbus.Interface(bus.get_object("org.ofono", "/ril_0"), "org.ofono.ConnectionManager")
    paths = [p for p, props in cm.GetContexts() if props.get("Type") == "ims"]
    if not paths:
        sys.exit("ofono has no 'ims' context on /ril_0")
    ctx = dbus.Interface(bus.get_object("org.ofono", paths[0]), "org.ofono.ConnectionContext")
    if not ctx.GetProperties().get("Active"):
        print(f"activating {paths[0]} ...")
        ctx.SetProperty("Active", dbus.Boolean(True), timeout=60)
    for _ in range(20):
        p = ctx.GetProperties()
        s4, s6 = p.get("Settings", {}), p.get("IPv6.Settings", {})
        if s4.get("ProxyCSCF") or s6.get("ProxyCSCF"):
            break
        time.sleep(0.5)
    else:
        sys.exit("IMS context is up but has no P-CSCF address")

    def strs(v):
        return [str(x) for x in v]

    cscf = strs(s4.get("ProxyCSCF", [])) + strs(s6.get("ProxyCSCF", []))
    dns = strs(s4.get("DomainNameServers", [])) + strs(s6.get("DomainNameServers", []))
    uniq = lambda seq: list(dict.fromkeys(seq))
    return {
        "ip4": str(s4.get("Address", "")), "ip6": str(s6.get("Address", "")).split("/")[0],
        "pcscf4": uniq(a for a in cscf if ":" not in a), "pcscf6": uniq(a for a in cscf if ":" in a),
        "dns4": uniq(a for a in dns if ":" not in a), "dns6": uniq(a for a in dns if ":" in a),
    }, str(s4.get("Interface") or s6.get("Interface") or "")


def counters(iface):
    with open("/proc/net/dev") as f:
        for line in f:
            name, _, rest = line.partition(":")
            if name.strip() == iface:
                v = rest.split()
                return f"rx {v[1]} pkts, tx {v[9]} pkts"
    return "n/a"


def mask(text):
    """Hide phone numbers / IMSI in printed text (all but the last 2 digits)."""
    if RAW:
        return text
    return re.sub(r"\d{7,}", lambda m: "*" * (len(m.group()) - 2) + m.group()[-2:], text)


def decode_3010(d):
    """Incoming call (RilIndCallRing)."""
    ctype, cid, n = struct.unpack_from("<HBH", d)
    number = d[5:5 + n].decode("utf-8", "replace")
    sdp, = struct.unpack_from("<H", d, 5 + n)
    return f"*** 3010 INCOMING CALL: callId {cid}, callType {ctype:#x}, from '{mask(number)}', SDP {sdp} bytes"


def decode_3011(d):
    """Call state change (RilIndCallStatus)."""
    ctype, cid, state, multi, users = struct.unpack_from("<HBBBB", d)
    text = f"*** 3011 CALL STATUS: callId {cid}, callType {ctype:#x}, {CALL_STATE.get(state, state)}"
    if multi != 1:
        reason, cause = d[6], d[7]
        text += f", stateReason {reason}, endCause {cause}"
    return text


def decode_3012(d):
    if len(d) < 12:
        return f"short 3012: {d.hex()}"
    state, feature, bits, code, ulen, rlen = struct.unpack_from("<BBiHHH", d)
    text = d[12:12 + ulen + rlen].decode("utf-8", "replace")
    return (f"*** 3012 REGISTRATION: state {state} ({REG_STATE.get(state, '?')}), feature {feature}, "
            f"featureBitmask {bits:#x}, statusCode {code}, uriLen {ulen}, reasonLen {rlen}, text '{mask(text)}'")


def decode_3066(d):
    """Codec of the call (RilIndCodecInfo)."""
    cid, quality, bmin, bmax, bcur, wmin, wmax, wcur = struct.unpack_from("<Biiiiiii", d)
    return (f"*** 3066 CODEC: callId {cid}, {QUALITY.get(quality, quality)}, bitrate {bcur} ({bmin}-{bmax}), "
            f"bandwidth {wcur} ({wmin}-{wmax})")


def decode_3051(d):
    """RTP statistics (RilIndVoiceRtpQuality)."""
    cid, ms, tx, rx, txlost, rxlost, jit, jitmax, rtt = struct.unpack_from("<Biiiiiiii", d)
    rtp_dead, rx_silent, tx_silent = d[33:36]
    return (f"*** 3051 VOICE RTP: {ms / 1000:.0f} s, sent {tx} packets, received {rx}, lost {txlost}/{rxlost}, "
            f"jitter {jit}/{jitmax}, rtp inactive {rtp_dead}, rx silence {rx_silent}, tx silence {tx_silent}")


QUALITY = {0: "unspecified", 1: "AMR-NB", 2: "AMR-WB (HD)", 3: "GSM-EFR", 4: "GSM-FR", 5: "GSM-HR",
           10: "EVS-NB", 11: "EVS-WB (HD)", 12: "EVS-SWB (HD)", 13: "EVS-FB (HD)"}


class CallAudio:
    """Put the Android audio HAL in call mode through PulseAudio (droid card)."""

    USER = "phablet"

    def __init__(self, output):
        self.output, self.saved, self.sink = output, None, None
        self.card, self.active, self.profiles = self._find_card()
        print(f"audio card: {self.card}, active profile: {self.active}, profiles: {self.profiles}")
        voice = [p for p in self.profiles if re.search(r"voice[-_ ]?call", p, re.I)]
        self.voice = voice[0] if voice else None
        if not self.voice:
            print("no voice call profile found: the call will have no audio")

    def _pactl(self, *args):
        import pwd
        uid = pwd.getpwnam(self.USER).pw_uid
        cmd = ["runuser", "-u", self.USER, "--", "env", "LC_ALL=C", f"XDG_RUNTIME_DIR=/run/user/{uid}", "pactl"]
        try:
            res = subprocess.run(cmd + list(args), capture_output=True, text=True, timeout=5)
        except (OSError, subprocess.TimeoutExpired) as e:
            print(f"    pactl {' '.join(args)}: {e}", flush=True)
            return ""
        if args[0] != "list":
            print(f"    pactl {' '.join(args)}: {res.stderr.strip() or 'ok'}", flush=True)
        return res.stdout

    def _find_card(self):
        for block in self._pactl("list", "cards").split("\n\n"):
            name = re.search(r"^\s*Name: (\S+)", block, re.M)
            if not name or "droid" not in name.group(1):
                continue
            sect = re.search(r"^\tProfiles:\n((?:\t\t.*\n)+)", block + "\n", re.M)
            profs = re.findall(r"^\t\t(\S+): ", sect.group(1), re.M) if sect else []
            act = re.search(r"^\tActive Profile: (.+)$", block, re.M)
            return name.group(1), act.group(1) if act else None, profs
        return None, None, []

    def _find_sink(self):
        """First droid sink that has an earpiece or speaker port: name, active port, ports."""
        for block in self._pactl("list", "sinks").split("\n\n"):
            name = re.search(r"^\s*Name: (\S+)", block, re.M)
            sect = re.search(r"^\tPorts:\n((?:\t\t.*\n)+)", block + "\n", re.M)
            ports = re.findall(r"^\t\t(\S+): ", sect.group(1), re.M) if sect else []
            if name and any(self.output in x for x in ports):
                act = re.search(r"^\tActive Port: (.+)$", block, re.M)
                return name.group(1), act.group(1) if act else None, ports
        return None, None, []

    def start(self):
        if not self.voice or self.saved:
            return
        print(f"{time.strftime('%H:%M:%S')} >>> AUDIO on, {self.output}", flush=True)
        self.saved = self.active
        _, self.port, _ = self._find_sink()
        self._pactl("set-card-profile", self.card, self.voice)
        self.sink, _, ports = self._find_sink()
        want = [p for p in ports if self.output in p]
        print(f"    sink {self.sink}, ports {ports}", flush=True)
        if want:
            # a detour through the parking port forces the HAL to apply the route
            if "output-parking" in ports:
                self._pactl("set-sink-port", self.sink, "output-parking")
            self._pactl("set-sink-port", self.sink, want[0])

    def stop(self):
        if not self.saved:
            return
        print(f"{time.strftime('%H:%M:%S')} >>> AUDIO off", flush=True)
        self._pactl("set-card-profile", self.card, self.saved)
        sink, _, ports = self._find_sink()
        if self.port and self.port in ports:
            if "output-parking" in ports:
                self._pactl("set-sink-port", sink, "output-parking")
            self._pactl("set-sink-port", sink, self.port)
        self.saved = None


class CallBot:
    """Answer an incoming call after `answer` s, hang it up after `talk` s."""

    ANSWER = "101:010001000000"     # callType 1 voice, direction 1 send+recv, video port 0

    NO_ANSWER = 40

    def __init__(self, answer, talk, audio=None, number=None):
        self.number, self.active, self.proc = number, False, None
        self.answer, self.talk, self.audio = answer, talk, audio
        self.call, self.timers, self.registered = None, [], False

    def _hangup(self, why):
        if self.call is not None:
            self._say(f"HANGUP ({why})", "102:" + bytes([self.call, 1, 0]).hex())

    def _finish(self):
        if self.proc and self.proc.poll() is None:
            self.proc.send_signal(signal.SIGINT)    # the probe unregisters and exits

    def _say(self, what, msg, show=True):
        print(f"{time.strftime('%H:%M:%S')} >>> {what}{': ' + msg if show else ''}", flush=True)
        try:
            self.stdin.write(msg + "\n")
            self.stdin.flush()
        except (OSError, ValueError):
            print(">>> the probe is no longer running", flush=True)

    def _later(self, secs, func, *args):
        t = threading.Timer(secs, func, args)
        t.daemon = True
        self.timers.append(t)
        t.start()

    def stop(self):
        for t in self.timers:
            t.cancel()
        self.timers = []

    def event(self, msg, d):
        if msg == 3012 and d[0] == 2 and not self.registered:
            self.registered = True
            self._say("registration state: IMS on cellular", "48:" + struct.pack("<ii", 1, 1).hex())
            if self.number:
                self._later(2, self._say, f"DIAL {mask(self.number)}", "100:" + dial(self.number).hex(), False)
        elif msg == 3010 and self.call is None and self.answer is not None:
            self.call = d[2]
            self._later(self.answer, self._say, "ANSWER", self.ANSWER)
        elif msg == 3011:
            if self.call is None and self.number and d[3] in (0, 2, 3):
                self.call = d[2]
                self._later(self.NO_ANSWER, lambda: self.active or self._hangup("no answer"))
            if d[2] != self.call:
                return
            if d[3] in (0, 2, 3) and self.audio:    # also while dialing: ringback tone
                self.audio.start()
            if d[3] == 0 and not self.active:       # ACTIVE
                self.active = True
                self._later(self.talk, self._hangup, "end of test")
            elif d[3] == 6:                         # RELEASED
                self.stop()
                self.call = None
                if self.audio:
                    self.audio.stop()
                threading.Timer(3, self._finish).start()


DECODERS = {3010: decode_3010, 3011: decode_3011, 3012: decode_3012,
            3051: decode_3051, 3066: decode_3066}


def run_probe(secs, msgs, bot=None):
    """Run the probe, echo its output, decode 3012. Returns the states seen."""
    states, cur, buf, want = [], None, bytearray(), 0

    def flush():
        if cur in DECODERS and buf:
            try:
                print(time.strftime("%H:%M:%S"), DECODERS[cur](bytes(buf)), flush=True)
            except (struct.error, IndexError):
                print(f"*** {cur}: could not decode {len(buf)} bytes")
            if cur == 3012:
                states.append(buf[0])
            if bot:
                bot.event(cur, bytes(buf))

    p = subprocess.Popen(["stdbuf", "-oL", PROBE, "-t", str(secs)] + (["-i"] if bot else []) + msgs,
                         stdin=subprocess.PIPE if bot else subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    if bot:
        bot.stdin, bot.proc = p.stdin, p
    while True:
        line = p.stdout.readline()
        if not line:
            break
        if re.fullmatch(r"\s+([0-9a-f]{2}\s*)+", line):
            buf += bytes.fromhex(line)
            if cur in DECODERS and len(buf) >= want:
                flush()
                buf = bytearray()
        elif not line.startswith("  data"):
            flush()
            m = re.match(r"INDICATION.* msgId=(\d+)", line)
            cur, buf = (int(m.group(1)) if m else None), bytearray()
            m = re.search(r" length=(\d+)", line)
            want = int(m.group(1)) if m else 0
        # 2016 physical channel configs: long, not useful; call/registration
        # data holds phone numbers: only the decoded, masked line is shown
        if cur != 2016 and (cur not in DECODERS or RAW):
            print(f"{time.strftime('%H:%M:%S')} {line}", end="", flush=True)
    flush()
    if bot:
        bot.stop()
    p.wait()
    return states


class Output:
    """stdout plus optional log file; survives a dead pipe (Ctrl+C kills tee)."""

    def __init__(self, path):
        self.out, self.log = sys.stdout, open(path, "w") if path else None

    def write(self, text):
        for f in (self.out, self.log):
            try:
                if f:
                    f.write(text)
                    f.flush()
            except OSError:
                if f is self.out:
                    self.out = None
        return len(text)

    def flush(self):
        pass


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--offering", type=lambda v: int(v, 0), default=DEFAULT_OFFERING)
    ap.add_argument("--no-hidden-menu", action="store_true")
    ap.add_argument("--omadm", action="store_true", help="also send the OMA-DM hidden menu item (tag 777)")
    ap.add_argument("--time", type=int, default=60)
    ap.add_argument("--dry-run", action="store_true", help="print the messages (test addresses), send nothing")
    ap.add_argument("--answer", type=float, metavar="S", help="answer an incoming call after S seconds")
    ap.add_argument("--talk", type=float, default=15, metavar="S", help="hang it up after S seconds (default 15)")
    ap.add_argument("--audio", choices=("speaker", "earpiece"), help="route the call audio during the call")
    ap.add_argument("--dial", dest="number", metavar="NUMBER", help="place a call once registered")
    ap.add_argument("--codec", type=int, choices=range(1, 9), metavar="N",
                    help="preferred audio codec: 1 AMR-WB+AMR-NB, 2 AMR-WB, 3 AMR-NB+AMR-WB, 4 AMR-NB, "
                         "5 EVS+AMR-WB+AMR-NB, 6 EVS+AMR-WB, 7 EVS+AMR-NB+AMR-WB, 8 EVS+AMR-NB")
    ap.add_argument("--log", metavar="FILE", help="also write the output to FILE")
    ap.add_argument("--raw", action="store_true", help="show phone numbers and raw call/registration data")
    a = ap.parse_args()
    if a.number and (not re.fullmatch(r"\+?\d{9,15}", a.number)):
        sys.exit("--dial wants a full phone number (9 to 15 digits); short and emergency numbers are refused")
    if a.number and a.answer is not None:
        sys.exit("use --dial or --answer, not both")
    sys.stdout = sys.stderr = Output(a.log)
    # Ctrl+C: the probe gets the signal too and exits; keep going to the cleanup
    signal.signal(signal.SIGINT, lambda *_: None)
    global RAW
    RAW = a.raw

    iface = ""
    if a.dry_run:
        pdn = dict(ip4="192.0.2.1", ip6="", pcscf4=["192.0.2.2"], pcscf6=[], dns4=[], dns6=[])
    else:
        if os.geteuid():
            sys.exit("run as root (sudo)")
        pdn, iface = ims_context()
    print("IMS PDN:", pdn, iface)
    print(f"offering {a.offering} ({a.offering:#x}), hidden menu {'no' if a.no_hidden_menu else 'yes'}")

    # 138 first: an earlier run that was killed can leave the stack registered,
    # and then the modem sends no new 3012
    msgs = ["37", "138:0101", "45:01000000", "137:0101"]
    if not a.no_hidden_menu:
        msgs += ["104:" + hidden_menu_part1(codec=a.codec).hex(), "104:" + hidden_menu(0, MEDIA_INFO).hex()]
    if a.omadm:
        msgs.append("104:" + hidden_menu(0, item_int(777, 1)).hex())
    msgs.append("105:" + add_pdn(**pdn, offering=a.offering).hex())
    if a.dry_run:
        print("\n".join(msgs))
        return

    print("before:", counters(iface))
    audio = CallAudio(a.audio) if a.audio else None
    bot = CallBot(a.answer, a.talk, audio, a.number) if a.number or a.answer is not None else None
    try:
        states = run_probe(a.time, msgs, bot)
    finally:
        if audio:
            audio.stop()
    print("after: ", counters(iface))
    print("--- cleanup: STACK_STOP, voice operation off")
    run_probe(2, (["48:" + bytes(8).hex()] if bot and bot.registered else []) + ["138:0101", "45:00000000"])
    print("RESULT:", "REGISTERED" if 2 in states or 3 in states else
          f"not registered (states seen: {states or 'none'})")
    print("Reboot the phone before using it for calls.")


if __name__ == "__main__":
    main()
