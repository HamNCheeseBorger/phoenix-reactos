#!/bin/bash
# Linux Mint / Ubuntu 24.04-compatible AMD64 development host.
# Requires git, apt-get, dpkg-deb, a native C/C++ compiler and QEMU/KVM.
# Uses distro packages in a project directory; does not install system packages.
set -euo pipefail
cd "$(dirname "$0")"
revision=f931465ce595b06cf24fc3134450cabfffc6bfc9
mkdir -p toolchain/packages toolchain/root lab logs
if [[ ! -d source/.git ]]; then
  git init source
  git -C source remote add origin https://github.com/reactos/reactos.git
  git -C source fetch --depth=1 origin "$revision"
  git -C source checkout --detach FETCH_HEAD
fi
[[ "$(git -C source rev-parse HEAD)" = "$revision" ]] || {
  echo "Existing source checkout differs from baseline; refusing to overwrite." >&2
  exit 1
}
(
  cd toolchain/packages
  apt-get download binutils-mingw-w64-x86-64 bison cmake cmake-data flex \
    gcc-mingw-w64-base gcc-mingw-w64-x86-64-posix \
    gcc-mingw-w64-x86-64-posix-runtime g++-mingw-w64-x86-64-posix \
    libgmp-dev libjsoncpp25 libmpc-dev libmpfr-dev librhash0 m4 \
    mingw-w64-common mingw-w64-x86-64-dev ninja-build
  for package in *.deb; do dpkg-deb -x "$package" ../root; done
  printf '%s\n' *.deb > ../../logs/toolchain-packages.txt
)
(
  cd toolchain/root/usr/bin
  ln -sfn x86_64-w64-mingw32-gcc-posix x86_64-w64-mingw32-gcc
  ln -sfn x86_64-w64-mingw32-g++-posix x86_64-w64-mingw32-g++
)
source env.sh
cmake --version
ninja --version
x86_64-w64-mingw32-gcc --version
