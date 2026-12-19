#!/bin/bash
# Native synthetic fixtures and fresh disposable FAT12 image.
set -euo pipefail
cd "$(dirname "$0")/../../.."
source env.sh
umask 077
dir=$(mktemp -d "$PWD/lab/regression3p-XXXXXXXX")
fixture=tests/fixtures/phase3p
name=api-ms-win-power-setting-l1-1-0
printf 'LIBRARY %s.dll\nEXPORTS\nPowerGetActiveScheme\nPowerReadACValue\nPowerReadDCValue\n' "$name" >"$dir/$name.def"
x86_64-w64-mingw32-dlltool -d "$dir/$name.def" -l "$dir/$name.a"
x86_64-w64-mingw32-gcc -Os -std=c99 -Wall -Wextra -Wno-cast-function-type -static -Wl,--subsystem,console:5.02 -o "$dir/PHX3P.EXE" tests/phase3p-regression.c -ladvapi32
x86_64-w64-mingw32-gcc -Os -shared -static -o "$dir/PHXSTAT.DLL" "$fixture/static.c" "$dir/$name.a"
printf 'LIBRARY PHXFW\nEXPORTS\nForwardRead=api-ms-win-power-setting-l1-1-0.PowerReadACValue\n' >"$dir/forward.def"
x86_64-w64-mingw32-gcc -Os -shared -static -o "$dir/PHXFW.DLL" "$fixture/poison.c" "$dir/forward.def"
x86_64-w64-mingw32-gcc -Os -shared -static -o "$dir/POISON.DLL" "$fixture/poison.c"
mformat -C -i "$dir/regression.img" -f 1440 ::
mcopy -i "$dir/regression.img" "$dir"/PHX3P.EXE "$dir"/PHXSTAT.DLL "$dir"/PHXFW.DLL ::
mmd -i "$dir/regression.img" ::shadow
mcopy -i "$dir/regression.img" "$dir/POISON.DLL" "::shadow/$name.dll"
printf '%s\n' "$dir" >lab/latest-regression3p-dir
printf 'Regression floppy: %s\n' "$dir/regression.img"
