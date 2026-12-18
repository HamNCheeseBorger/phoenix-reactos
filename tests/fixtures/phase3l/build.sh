#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/../../.."
source env.sh
out=$(mktemp -d "$PWD/lab/regression3l-XXXXXXXX")
x86_64-w64-mingw32-gcc -O2 -Wall -static -o "$out/PHX3L.EXE" tests/phase3l-regression.c
mformat -C -i "$out/regression.img" -f 1440 ::
mcopy -i "$out/regression.img" "$out/PHX3L.EXE" ::PHX3L.EXE
printf '%s\n' "$out" >lab/latest-regression3l-dir
mdir -i "$out/regression.img" ::
