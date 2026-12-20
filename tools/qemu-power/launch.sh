#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-or-later
# Launch only a fresh, diskless and offline QEMU LiveCD session.
set -euo pipefail
cd "$(dirname "$0")/../.."
umask 077
if [[ $# != 1 || ! -f "$1" || "$1" != lab/api-live-*/phoenix-api-live.iso || "$1" == *,* ]]; then
  echo 'Usage: bash tools/qemu-power/launch.sh lab/api-live-XXXXXXXX/phoenix-api-live.iso' >&2
  exit 2
fi
iso="$PWD/$1"
src="$(cat lab/latest-regression3s-dir)/regression.img"
test -f "$src"
p=$(mktemp -d lab/new3s-XXXXXXXX)
cp "$src" "$p/regression.img"
echo "$iso" >"$p/iso-path"
printf 'Guest directory %s\n' "$p"
printf 'In a second terminal run python3 tools/qemu-power/controller.py %s\n' "$p"
display=()
if [[ ${PHX_HEADLESS:-0} == 1 ]]; then display=(-display none); fi
exec qemu-system-x86_64 -name "PhoenixReactOS-Phase3S-${p##*/}" \
  -machine pc-i440fx-8.2,accel=kvm -cpu host -smp 1 -m 1024 -nic none -vga std \
  -serial "file:$p/serial.log" \
  -chardev "socket,id=pm,path=$p/pm.sock,server=on,wait=off" -serial chardev:pm \
  -parallel none -monitor none -qmp "unix:$p/qmp.sock,server=on,wait=off" \
  -sandbox on,obsolete=deny,elevateprivileges=deny,spawn=deny,resourcecontrol=deny \
  -drive "file=$iso,format=raw,media=cdrom,readonly=on,if=ide,index=2" \
  -drive "file=$p/regression.img,format=raw,if=floppy,index=0" \
  -boot order=d "${display[@]}"
