#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-or-later
# This optional driver is for the offline QEMU regression guest only.
set -euo pipefail
cd "$(dirname "$0")/../../.."
source env.sh
umask 077
dir=$(mktemp -d "$PWD/lab/regression3s-XXXXXXXX")
cc=x86_64-w64-mingw32-gcc
"$cc" -std=c99 -Os -Wall -Wextra -Werror -ffreestanding -fno-stack-protector -mno-red-zone \
  -nostdlib -isystem "$PWD/toolchain/root/usr/x86_64-w64-mingw32/include/ddk" \
  -Isource/win32ss/include -Wl,--subsystem,native:5.02,--entry,DriverEntry,--image-base,0x10000 \
  -shared -o "$dir/PHXVM.SYS" tools/qemu-power/adapter.c -lntoskrnl
"$cc" -std=c99 -Os -Wall -Wextra -Werror -static -Wl,--subsystem,console:5.02 \
  -o "$dir/PHX3S.EXE" tests/phase3s-regression.c -luser32 -ladvapi32
mformat -C -i "$dir/regression.img" -f 1440 ::
mcopy -i "$dir/regression.img" "$dir/PHX3S.EXE" "$dir/PHXVM.SYS" ::
printf '%s\n' "$dir" >lab/latest-regression3s-dir
printf 'Regression floppy: %s\n' "$dir/regression.img"
