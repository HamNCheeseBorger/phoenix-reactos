#!/bin/bash
set -euo pipefail
umask 077
cd "$(dirname "$0")"
mkdir -p lab
iso="$PWD/build-amd64/bootcd.iso"
test -f "$iso"
if [[ ! -e lab/reactos-amd64.qcow2 ]]; then
 qemu-img create -f qcow2 lab/reactos-amd64.qcow2 16G
fi
cd lab
exec qemu-system-x86_64 -name PhoenixReactOS -machine pc-i440fx-8.2,accel=kvm -cpu host -smp 1 -m 2048 -nic none -vga std -serial "file:serial-$(date +%Y%m%d-%H%M%S).log" -parallel none -monitor none -sandbox on,obsolete=deny,elevateprivileges=deny,spawn=deny,resourcecontrol=deny -drive file=reactos-amd64.qcow2,format=qcow2,if=ide,index=0 -drive "file=$iso,format=raw,media=cdrom,readonly=on,if=ide,index=2" -boot order=c,once=d -display gtk -qmp unix:qmp.sock,server=on,wait=off
