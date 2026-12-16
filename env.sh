# Source only in the project shell. No system-wide installation.
PHOENIX_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
export PATH="$PHOENIX_ROOT/toolchain/root/usr/bin:$PATH"
export LD_LIBRARY_PATH="$PHOENIX_ROOT/toolchain/root/usr/lib/x86_64-linux-gnu${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export BISON_PKGDATADIR="$PHOENIX_ROOT/toolchain/root/usr/share/bison"
export M4="$PHOENIX_ROOT/toolchain/root/usr/bin/m4"
