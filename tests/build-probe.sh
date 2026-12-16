#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
source env.sh
mkdir -p lab
# Each run gets new media; never overwrite an attached image.
out="$(mktemp -d "$PWD/lab/probe-XXXXXXXX")"
mkdir "$out/cd"
x86_64-w64-mingw32-gcc -std=c99 -Os -Wall -Wextra -static -Wl,--subsystem,console:5.02 -o "$out/cd/PHXPROBE.EXE" tests/api-probe.c
x86_64-w64-mingw32-objdump -p "$out/cd/PHXPROBE.EXE" >"$out/probe-pe.txt"
xorriso -as mkisofs -quiet -V PHXTEST -o "$out/probe.iso" "$out/cd"
mformat -C -i "$out/probe.img" -f 1440 ::
mcopy -i "$out/probe.img" "$out/cd/PHXPROBE.EXE" ::PHXPROBE.EXE
sha256sum "$out/cd/PHXPROBE.EXE" "$out/probe.iso" "$out/probe.img"
printf 'Offline floppy: %s\n' "$out/probe.img"
