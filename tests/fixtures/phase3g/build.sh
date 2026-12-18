#!/bin/bash
# Fresh FAT image with native x64 tests and distinct original data fixtures.
set -euo pipefail
cd "$(dirname "$0")/../../.."
source env.sh
out=$(mktemp -d "$PWD/lab/regression3g-XXXXXXXX")
x86_64-w64-mingw32-gcc -O2 -Wall -static -o "$out/PHX3G.EXE" tests/phase3g-regression.c
x86_64-w64-mingw32-gcc -O2 -Wall -static -o "$out/PHXNX.EXE" tests/phase3g-nx-probe.c
python3 - "$out" <<'PY'
from pathlib import Path
import sys
out=Path(sys.argv[1])
for name in ('PHXLOW.BIN','PHXTHR.BIN'):
    (out/name).write_bytes(b''.join(bytes([0x31+i])*4096 for i in range(8)))
(out/'PHXNX.BIN').write_bytes(bytes([0xb8,42,0,0,0,0xc3])+bytes(4090))
PY
mformat -C -i "$out/regression.img" -f 1440 ::
for file in "$out"/*.EXE "$out"/*.BIN; do mcopy -i "$out/regression.img" "$file" "::$(basename "$file")"; done
printf '%s\n' "$out" >lab/latest-regression3g-dir
mdir -i "$out/regression.img" ::
