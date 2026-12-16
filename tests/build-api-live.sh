#!/bin/bash
# Generate a fresh live test ISO from the existing baseline build graft list.
# This is deliberately not a full clean rebuild. It does not overwrite bootcd.iso.
set -euo pipefail
cd "$(dirname "$0")/.."
source env.sh
root="$PWD"
mkdir -p lab
out="$(mktemp -d "$root/lab/api-live-XXXXXXXX")"
cmake --build build-amd64 --target kernel32 --parallel "${JOBS:-6}"
(
  cd build-amd64/boot
  ../host-tools/bin/mkisofs -quiet -o "$out/phoenix-api-live.iso" \
    -iso-level 4 -publisher "ReactOS Project" -preparer "ReactOS Project" \
    -volid ReactOS -volset ReactOS \
    -eltorito-platform x86 -eltorito-boot loader/isoboot.bin -no-emul-boot -boot-load-size 4 \
    -eltorito-alt-boot -eltorito-platform efi -eltorito-boot loader/efisys.bin -no-emul-boot \
    -hide boot.catalog -sort bootfiles.sort -duplicates-once -no-cache-inodes \
    -graft-points -path-list bootcd.Debug.lst
  ../host-tools/bin/isohybrid -b freeldr/bootsect/isombr.bin -t 0x96 "$out/phoenix-api-live.iso"
)
sha256sum "$out/phoenix-api-live.iso"
printf 'Live test ISO: %s\n' "$out/phoenix-api-live.iso"
