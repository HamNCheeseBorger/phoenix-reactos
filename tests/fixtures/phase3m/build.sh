#!/bin/bash
# Build native AMD64 synthetic runtime exception regression and helper DLL.
set -euo pipefail
cd "$(dirname "$0")/../../.."
source env.sh
umask 077
dir=$(mktemp -d "$PWD/lab/regression3m-XXXXXXXX")
x86_64-w64-mingw32-gcc -Os -std=c99 -Wall -Wextra -Wno-cast-function-type -static \
    -Wl,--subsystem,console:5.02 -I source/sdk/include \
    -o "$dir/PHX3M.EXE" tests/phase3m-regression.c -ladvapi32
x86_64-w64-mingw32-gcc -Os -std=c99 -Wall -Wextra -static -shared \
    -I source/sdk/include -o "$dir/PHXWER.DLL" tests/fixtures/phase3m/module.c
x86_64-w64-mingw32-gcc -Os -std=c99 -Wall -Wextra -Wno-cast-function-type -nostdlib \
    -Wl,--entry,CrashEntry,--subsystem,console:5.02 -I source/sdk/include \
    -o "$dir/PHXCRASH.EXE" tests/fixtures/phase3m/crash.c -lkernel32 -ladvapi32
mformat -C -i "$dir/regression.img" -f 1440 ::
mcopy -i "$dir/regression.img" "$dir/PHX3M.EXE" "$dir/PHXWER.DLL" "$dir/PHXCRASH.EXE" ::
printf '%s\n' "$dir" > lab/latest-regression3m-dir
printf 'Regression floppy: %s\n' "$dir/regression.img"
