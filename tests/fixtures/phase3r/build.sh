#!/bin/bash
# Native synthetic fixtures and fresh disposable FAT12 image.
set -euo pipefail
cd "$(dirname "$0")/../../.."
source env.sh
umask 077
dir=$(mktemp -d "$PWD/lab/regression3r-XXXXXXXX")
fixture=tests/fixtures/phase3r
name=api-ms-win-power-base-l1-1-0
printf 'LIBRARY %s.dll\nEXPORTS\nCallNtPowerInformation\nPowerDeterminePlatformRoleEx\n' "$name" >"$dir/$name.def"
cc -std=c99 -Wall -Wextra -Werror -I source/sdk/include/reactos "$fixture/profile-parser.c" -o "$dir/profile-parser"
"$dir/profile-parser"
x86_64-w64-mingw32-dlltool -d "$dir/$name.def" -l "$dir/$name.a"
x86_64-w64-mingw32-gcc -Os -std=c99 -Wall -Wextra -Wno-cast-function-type -static -Wl,--subsystem,console:5.02 -o "$dir/PHX3R.EXE" tests/phase3r-regression.c -ladvapi32
x86_64-w64-mingw32-gcc -Os -shared -static -o "$dir/PHXSTAT.DLL" "$fixture/static.c" "$dir/$name.a"
printf 'LIBRARY PHXFW\nEXPORTS\nForwardPower=api-ms-win-power-base-l1-1-0.CallNtPowerInformation\n' >"$dir/forward.def"
x86_64-w64-mingw32-gcc -Os -shared -static -o "$dir/PHXFW.DLL" "$fixture/poison.c" "$dir/forward.def"
x86_64-w64-mingw32-gcc -Os -shared -static -o "$dir/POISON.DLL" "$fixture/poison.c"
mformat -C -i "$dir/regression.img" -f 1440 ::
mcopy -i "$dir/regression.img" "$dir"/PHX3R.EXE "$dir"/PHXSTAT.DLL "$dir"/PHXFW.DLL ::
mmd -i "$dir/regression.img" ::shadow
mcopy -i "$dir/regression.img" "$dir/POISON.DLL" "::shadow/$name.dll"
printf '%s\n' "$dir" >lab/latest-regression3r-dir
printf 'Regression floppy: %s\n' "$dir/regression.img"
