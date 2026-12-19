#!/bin/bash
# Native synthetic fixtures and fresh disposable FAT12 image.
set -euo pipefail
cd "$(dirname "$0")/../../.."
source env.sh
umask 077
dir=$(mktemp -d "$PWD/lab/regression3q-XXXXXXXX")
fixture=tests/fixtures/phase3q
name=api-ms-win-shcore-scaling-l1-1-1
printf 'LIBRARY %s.dll\nEXPORTS\nGetDpiForMonitor\nGetScaleFactorForMonitor\nSetProcessDpiAwareness\n' "$name" >"$dir/$name.def"
x86_64-w64-mingw32-dlltool -d "$dir/$name.def" -l "$dir/$name.a"
x86_64-w64-mingw32-gcc -Os -std=c99 -Wall -Wextra -Wno-cast-function-type -static -Wl,--subsystem,console:5.02 -o "$dir/PHX3Q.EXE" tests/phase3q-regression.c -luser32 -lgdi32
x86_64-w64-mingw32-gcc -Os -shared -static -o "$dir/PHXSTAT.DLL" "$fixture/static.c" "$dir/$name.a"
printf 'LIBRARY PHXFW\nEXPORTS\nForwardDpi=api-ms-win-shcore-scaling-l1-1-1.GetDpiForMonitor\n' >"$dir/forward.def"
x86_64-w64-mingw32-gcc -Os -shared -static -o "$dir/PHXFW.DLL" "$fixture/poison.c" "$dir/forward.def"
x86_64-w64-mingw32-gcc -Os -shared -static -o "$dir/POISON.DLL" "$fixture/poison.c"
mformat -C -i "$dir/regression.img" -f 1440 ::
mcopy -i "$dir/regression.img" "$dir"/PHX3Q.EXE "$dir"/PHXSTAT.DLL "$dir"/PHXFW.DLL ::
mmd -i "$dir/regression.img" ::shadow
mcopy -i "$dir/regression.img" "$dir/POISON.DLL" "::shadow/$name.dll"
printf '%s\n' "$dir" >lab/latest-regression3q-dir
printf 'Regression floppy: %s\n' "$dir/regression.img"
