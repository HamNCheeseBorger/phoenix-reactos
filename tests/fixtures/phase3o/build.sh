#!/bin/bash
# Native AMD64 synthetic fixtures and an isolated writable FAT12 test image.
set -euo pipefail
cd "$(dirname "$0")/../../.."
source env.sh
umask 077
dir=$(mktemp -d "$PWD/lab/regression3o-XXXXXXXX")
fixture=tests/fixtures/phase3o
for mapping in \
 'api-ms-win-core-realtime-l1-1-1:QueryInterruptTimePrecise QueryUnbiasedInterruptTimePrecise' \
 'api-ms-win-core-handle-l1-1-0:CompareObjectHandles'; do
    name=${mapping%%:*}
    { echo "LIBRARY $name.dll"; echo EXPORTS; printf '%s\n' ${mapping#*:}; } >"$dir/$name.def"
    x86_64-w64-mingw32-dlltool -d "$dir/$name.def" -l "$dir/$name.a"
done
x86_64-w64-mingw32-gcc -Os -std=c99 -Wall -Wextra -Wno-cast-function-type -static \
   -Wl,--subsystem,console:5.02 -o "$dir/PHX3O.EXE" tests/phase3o-regression.c
x86_64-w64-mingw32-gcc -Os -Wall -Wextra -shared -static -o "$dir/PHXSTAT.DLL" \
    "$fixture/static.c" "$dir"/api-ms*.a
cat >"$dir/forward.def" <<'DEF'
LIBRARY PHXFW
EXPORTS
ForwardTime=api-ms-win-core-realtime-l1-1-1.QueryInterruptTimePrecise
ForwardCompare=api-ms-win-core-handle-l1-1-0.CompareObjectHandles
DEF
x86_64-w64-mingw32-gcc -Os -shared -static -o "$dir/PHXFW.DLL" "$fixture/poison.c" "$dir/forward.def"
x86_64-w64-mingw32-gcc -Os -shared -static -o "$dir/POISON.DLL" "$fixture/poison.c"
mformat -C -i "$dir/regression.img" -f 1440 ::
mcopy -i "$dir/regression.img" "$dir"/PHX3O.EXE "$dir"/PHXSTAT.DLL "$dir"/PHXFW.DLL ::
mmd -i "$dir/regression.img" ::shadow
for name in api-ms-win-core-realtime-l1-1-1 api-ms-win-core-handle-l1-1-0; do
    mcopy -i "$dir/regression.img" "$dir/POISON.DLL" "::shadow/$name.dll"
done
printf '%s\n' "$dir" > lab/latest-regression3o-dir
printf 'Regression floppy: %s\n' "$dir/regression.img"
