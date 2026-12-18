#!/bin/bash
# Fresh offline FAT12 image containing only the native Phase 3I probe.
set -euo pipefail
cd "$(dirname "$0")/../../.."
source env.sh
out=$(mktemp -d "$PWD/lab/regression3i-XXXXXXXX")
x86_64-w64-mingw32-gcc -O2 -Wall -static -o "$out/PHX3I.EXE" tests/phase3i-regression.c -lws2_32
mformat -C -i "$out/regression.img" -f 1440 ::
mcopy -i "$out/regression.img" "$out/PHX3I.EXE" ::PHX3I.EXE
printf '%s\n' "$out" >lab/latest-regression3i-dir
mdir -i "$out/regression.img" ::
