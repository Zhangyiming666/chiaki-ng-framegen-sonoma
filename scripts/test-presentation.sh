#!/bin/bash
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd -P)"
cd "$root"
mkdir -p build/presentation
if [[ "$#" -eq 0 ]]; then
    set -- 1080p-off 720p-fast 1080p-fast 1080p-balanced
fi
for mode in "$@"; do
    scratch="$(mktemp -d "$root/build/presentation/settings-$mode.XXXXXX")"
    CHIAKI_PROBE_SETTINGS="$scratch" /usr/bin/python3 - "$mode" <<'PY'
from pathlib import Path
import subprocess
import sys

mode = sys.argv[1]
app = Path("dist/Chiaki-ng-FrameGen-Sonoma.app/Contents/MacOS/Chiaki-ng-FrameGen-Sonoma").resolve()
log = Path("build/presentation") / (mode + ".log")
with log.open("w") as output:
    subprocess.run([str(app), "--offline-probe", mode], stdout=output,
                   stderr=subprocess.STDOUT, check=True, timeout=55)
lines = log.read_text(errors="replace").splitlines()
summary = [line for line in lines if "[fgmeasure]" in line or "[offline-probe]" in line]
if not any("[offline-probe]" in line for line in summary):
    raise RuntimeError(f"{mode}: probe exited without its completion record")
print(mode)
print("\n".join(summary))
PY
done
