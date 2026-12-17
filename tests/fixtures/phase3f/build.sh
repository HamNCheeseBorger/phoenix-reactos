#!/bin/bash
# Assemble a FAT test floppy with original native x64 fixture DLLs.
set -euo pipefail
cd "$(dirname "$0")/../../.."
source env.sh
out=$(mktemp -d "$PWD/lab/regression3f-XXXXXXXX")
mkdir -p "$out"/{APP,CWD,PATH,USER,USER2,PLUG,lib}
src="$PWD/tests/fixtures/phase3f"
cc=x86_64-w64-mingw32-gcc
marker() {
    local dir=$1 base=$2 value=$3
    "$cc" -shared -nostdlib -Wl,--entry,0 -Wl,--out-implib,"$out/lib/$base.a" -DMARKER="$value" \
        -o "$out/$dir/$base.DLL" "$src/marker.c"
}
importer() {
    local dir=$1 base=$2 dep=$3
    "$cc" -shared -nostdlib -Wl,--entry,0 -o "$out/$dir/$base.DLL" "$src/importer.c" "$out/lib/$dep.a"
}
forwarder() {
    local dir=$1 base=$2 target=$3
    printf 'LIBRARY %s.DLL\nEXPORTS\n Magic=%s.Magic\n' "$base" "$target" >"$out/lib/$base.def"
    "$cc" -shared -nostdlib -Wl,--entry,0 -Wl,--out-implib,"$out/lib/$base.a" \
        -o "$out/$dir/$base.DLL" "$out/lib/$base.def"
}
marker APP PHXSEL 100
marker USER PHXSEL 200
marker CWD PHXSEL 300
marker PATH PHXSEL 400
marker CWD PHXCWD 301
marker PATH PHXPATH 401
marker USER PHXUSR 210
marker USER PHXDATA 220
marker USER2 PHXUSER2 250
marker USER PHXDEP 333
importer APP PHXPAR PHXDEP
marker USER PHXTGT 555
marker CWD PHXTGT 955
forwarder APP PHXFWD PHXTGT
importer APP PHXFPAR PHXFWD
marker CWD PHXBAD 987
forwarder APP PHXFBAD PHXBAD
marker PLUG PHXDEP2 666
importer PLUG PHXPAR2 PHXDEP2
marker PLUG PHXTGT2 777
marker CWD PHXTGT2 977
forwarder PLUG PHXFWD2 PHXTGT2
importer PLUG PHXFPAR2 PHXFWD2
marker USER PHXCONC 888
"$cc" -O2 -Wall -static -o "$out/APP/PHX3F.EXE" tests/phase3f-regression.c
mformat -C -i "$out/regression.img" -f 1440 ::
for dir in APP CWD PATH USER USER2 PLUG; do
    mmd -i "$out/regression.img" "::/$dir"
    for file in "$out/$dir"/*; do mcopy -i "$out/regression.img" "$file" "::/$dir/$(basename "$file")"; done
done
printf '%s\n' "$out" >lab/latest-regression3f-dir
mdir -i "$out/regression.img" ::
echo "Regression floppy: $out/regression.img"
