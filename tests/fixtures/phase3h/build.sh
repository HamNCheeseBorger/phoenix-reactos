#!/bin/bash
# Fresh offline FAT12 image containing only the native Phase 3H probe.
set -euo pipefail
cd "$(dirname "$0")/../../.."
source env.sh
out=$(mktemp -d "$PWD/lab/regression3h-XXXXXXXX")
x86_64-w64-mingw32-gcc -O2 -Wall -static -o "$out/PHX3H.EXE" tests/phase3h-regression.c
mformat -C -i "$out/regression.img" -f 1440 ::
mcopy -i "$out/regression.img" "$out/PHX3H.EXE" ::PHX3H.EXE
printf '%s\n' "$out" >lab/latest-regression3h-dir
mdir -i "$out/regression.img" ::
