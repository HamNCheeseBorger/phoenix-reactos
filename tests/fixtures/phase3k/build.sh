#!/bin/bash
# Cold deterministic file data on a newly created offline FAT12 floppy.
set -euo pipefail
cd "$(dirname "$0")/../../.."
source env.sh
out=$(mktemp -d "$PWD/lab/regression3k-XXXXXXXX")
x86_64-w64-mingw32-gcc -O2 -Wall -static -o "$out/PHX3K.EXE" tests/phase3k-regression.c
python3 - "$out/PHXDATA.BIN" <<'PY'
import sys
with open(sys.argv[1],"wb") as f:
    for page in range(48):
        f.write(bytes([0x21+page%67])*4096)
PY
mformat -C -i "$out/regression.img" -f 1440 ::
mcopy -i "$out/regression.img" "$out/PHX3K.EXE" ::PHX3K.EXE
mcopy -i "$out/regression.img" "$out/PHXDATA.BIN" ::PHXDATA.BIN
printf '%s\n' "$out" >lab/latest-regression3k-dir
mdir -i "$out/regression.img" ::
