#!/bin/bash
# Build only synthetic native AMD64 PE fixtures and a disposable floppy.
set -euo pipefail
cd "$(dirname "$0")/../../.."
source env.sh
umask 077
dir=$(mktemp -d "$PWD/lab/regression3n-XXXXXXXX")
fixture=tests/fixtures/phase3n
for mapping in \
 'api-ms-win-core-synch-l1-2-0:WaitOnAddress WakeByAddressSingle WakeByAddressAll' \
 'api-ms-win-core-winrt-string-l1-1-0:WindowsCreateString WindowsCreateStringReference WindowsGetStringRawBuffer WindowsDeleteString' \
 'api-ms-win-core-winrt-l1-1-0:RoInitialize RoUninitialize RoActivateInstance RoGetActivationFactory'; do
    name=${mapping%%:*}
    { echo "LIBRARY $name.dll"; echo EXPORTS; printf '%s\n' ${mapping#*:}; } >"$dir/$name.def"
    x86_64-w64-mingw32-dlltool -d "$dir/$name.def" -l "$dir/$name.a"
done
x86_64-w64-mingw32-gcc -Os -std=c99 -Wall -Wextra -Wno-cast-function-type -static \
   -Wl,--subsystem,console:5.02 -o "$dir/PHX3N.EXE" tests/phase3n-regression.c -ladvapi32
x86_64-w64-mingw32-gcc -Os -Wall -Wextra -shared -static -o "$dir/PHXSTAT.DLL" \
    "$fixture/static.c" "$dir"/api-ms*.a
cat >"$dir/forward.def" <<'DEF'
LIBRARY PHXFW
EXPORTS
ForwardWait=api-ms-win-core-synch-l1-2-0.WaitOnAddress
ForwardString=api-ms-win-core-winrt-string-l1-1-0.WindowsCreateString
DEF
x86_64-w64-mingw32-gcc -Os -shared -static -o "$dir/PHXFW.DLL" "$fixture/poison.c" "$dir/forward.def"
x86_64-w64-mingw32-gcc -Os -shared -static -o "$dir/POISON.DLL" "$fixture/poison.c"
mformat -C -i "$dir/regression.img" -f 1440 ::
mcopy -i "$dir/regression.img" "$dir"/PHX3N.EXE "$dir"/PHXSTAT.DLL "$dir"/PHXFW.DLL ::
mmd -i "$dir/regression.img" ::shadow
for name in api-ms-win-core-synch-l1-2-0 api-ms-win-core-winrt-string-l1-1-0 api-ms-win-core-winrt-l1-1-0 combase; do
    mcopy -i "$dir/regression.img" "$dir/POISON.DLL" "::shadow/$name.dll"
done
printf '%s\n' "$dir" > lab/latest-regression3n-dir
printf 'Regression floppy: %s\n' "$dir/regression.img"
