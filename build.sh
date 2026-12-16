#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
source env.sh
cmake -S source -B build-amd64 -G Ninja -DCMAKE_TOOLCHAIN_FILE=toolchain-gcc.cmake -DARCH=amd64 -DCMAKE_BUILD_TYPE=Debug -DDLL_EXPORT_VERSION="${DLL_EXPORT_VERSION:-0x600}" -DENABLE_CCACHE=0 -DENABLE_ROSTESTS=0 -DENABLE_ROSAPPS=0
# Configure and build the native host tools first. Do not pass native
# include paths to the cross-compiler when compiling the guest OS.
ninja -C build-amd64 host-tools/src/host-tools-stamp/host-tools-configure
CPLUS_INCLUDE_PATH="$PHOENIX_ROOT/toolchain/root/usr/include/x86_64-linux-gnu:$PHOENIX_ROOT/toolchain/root/usr/include" cmake --build build-amd64/host-tools/bin --parallel "${JOBS:-6}"
cmake --build build-amd64 --target bootcd --parallel "${JOBS:-6}"
sha256sum build-amd64/bootcd.iso
