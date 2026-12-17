"""Apply one checkpoint series in a clean component checkout. Use --check for a dry run."""
import argparse
import os
from pathlib import Path
import subprocess
import tempfile

here = Path(__file__).resolve().parent
patches = here / "patches"
qtmir = here.parent / "qtmir-build" / "patches"
series = {
    "libhybris": ("7079712", [patches / "libhybris-hwc2.patch"]),
    "mir-v4": ("72f96d2", [patches / "mir-android2-v4.patch"]),
    "mir-v5": ("72f96d2", [patches / "mir-android2-v5.patch"]),
    "qtubuntu": ("b4f0209", list(patches.glob("0002-qtubuntu*"))),
    "qtmir": ("59ab057", sorted(qtmir.glob("*.patch"))),
    "qtquick": ("6ab9856", sorted(patches.glob("000[67]-qt5quick*"))),
}
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("component", choices=series)
parser.add_argument("checkout", type=Path)
parser.add_argument("--check", action="store_true")
args = parser.parse_args()
base, files = series[args.component]
repo = args.checkout.resolve()

def git(*argv, env=None):
    return subprocess.check_output(["git", "-C", str(repo), *map(str, argv)], env=env).strip()

expected = {"qtubuntu": 1, "qtquick": 2, "qtmir": 11}.get(args.component, 1)
if len(files) != expected:
    raise SystemExit("Incomplete patch series")
with tempfile.TemporaryDirectory() as tmp:
    env = dict(os.environ, GIT_INDEX_FILE=str(Path(tmp) / "index"))
    git("read-tree", base, env=env)
    for patch in files:
        git("apply", "--cached", "--check", patch, env=env)
        git("apply", "--cached", patch, env=env)
    git("diff", "--cached", "--check", base, env=env)
if not args.check:
    if git("rev-parse", "HEAD") != git("rev-parse", base) or git("status", "--porcelain"):
        raise SystemExit("Use a clean checkout at " + base)
    git("apply", "--index", *files)
print(args.component, base, len(files), "patches verified")
