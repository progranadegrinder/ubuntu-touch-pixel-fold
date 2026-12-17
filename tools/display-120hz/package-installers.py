"""Generate installer copies pinned to local build outputs. Run on the build host."""
from pathlib import Path
import argparse
import hashlib
import re

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("artifacts", type=Path)
parser.add_argument("output", type=Path)
args = parser.parse_args()
here = Path(__file__).resolve().parent
files = {
    "GFX": "graphics-android2.v4.so.16", "GFX_V5": "graphics-android2.v5.so.16",
    "HWC": "libhwc2.so.1.0.0", "COMPAT": "libhwc2_compat_layer.so",
    "QPA5": "libqpa-ubuntumirclient.refresh-fix.so", "QPA6": "libqpa-ubuntumirclient-qt6.refresh-fix.so",
    "OS": "OrientedShell.qml", "RS": "RotationStates.qml", "QTMIR": "libqt5mir1server.toggle.so.1",
    "QT5QUICK": "libQt5Quick.dynamic.so.5.15.13", "CLI": "felix-refresh-rate",
}
hashes = {}
for key, filename in files.items():
    data = (args.artifacts / filename).read_bytes()
    if not data:
        raise SystemExit("Empty artifact: " + filename)
    if ".so" in filename and (data[:6] != b"\x7fELF\x02\x01" or data[18:20] != b"\xb7\x00"):
        raise SystemExit("Expected AArch64 ELF: " + filename)
    hashes[key] = hashlib.sha256(data).hexdigest()
scripts = {}
for name in ("install-persistent-display-120hz.sh", "install-persistent-display-120hz-v5.sh"):
    source = (here / name).read_text()
    scripts[name] = re.sub(r"(?m)^readonly (\w+)_SHA=[0-9a-f]{64}$",
                           lambda m: "readonly " + m[1] + "_SHA=" + hashes[m[1]], source)
args.output.mkdir(parents=True, exist_ok=False)
for name, source in scripts.items():
    (args.output / name).write_bytes(source.encode())
(args.output / "SHA256SUMS").write_bytes("".join(
    hashes[key] + "  " + filename + "\n" for key, filename in files.items()).encode())
