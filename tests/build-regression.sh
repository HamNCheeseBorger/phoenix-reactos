#!/bin/bash
# Build targeted test media. Does not modify installed guests.
set -euo pipefail
cd "$(dirname "$0")/.."
source env.sh
umask 077
dir="$(mktemp -d "$PWD/lab/regression-XXXXXXXX")"
x86_64-w64-mingw32-gcc -Os -std=c99 -Wall -Wextra -static -Wl,--subsystem,console:5.02 -o "$dir/PHXREG.EXE" tests/api-regression.c
mformat -C -i "$dir/regression.img" -f 1440 ::
mcopy -i "$dir/regression.img" "$dir/PHXREG.EXE" ::PHXREG.EXE
printf '%s\n' "$dir" >lab/latest-regression-dir
printf 'Regression floppy: %s\n' "$dir/regression.img"
