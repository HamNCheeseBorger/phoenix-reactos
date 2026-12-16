# Phoenix ReactOS log
2026-12-15 — Phase 1
Source: official GitHub ReactOS master, f931465ce595b06cf24fc3134450cabfffc6bfc9 ([WINESYNC] Update). Shallow checkout in source/. No source changes.
Host Linux Mint, AMD64 24 logical threads, 15 GiB RAM, KVM available. Separate project; XP and Windows 7 images untouched.
Downloaded Ubuntu packages via apt-get download and extracted with dpkg-deb into toolchain/root; no system packages installed. CMake 3.28.3, Ninja 1.11.1, MinGW GCC/G++ 13-posix, Bison 3.8.2, Flex 2.6.4. env.sh sets project-local PATH, library and parser paths. Compiler smoke test produced PE32+ AMD64 executable (not run).
Configured source with CMake Ninja, toolchain-gcc.cmake, ARCH=amd64, Debug, DLL_EXPORT_VERSION=0x502, no ccache or bundled test/app modules. Stock CMake warned RosBE's customized CMake is recommended. First build stopped compiling GCC SEH plugin because gmp.h missing; extracted libgmp-dev, libmpfr-dev and libmpc-dev and built host-tools separately with local CPLUS_INCLUDE_PATH. All remaining host tools completed, resumed bootcd target using 6 jobs. Logs in logs/.
Next: verify build completion and ISO checksum, launch isolated VM with serial debug output, record desktop/boot result. Build may still fail due to toolchain mismatches; no compatibility claims until tested.

The NT 5.2 export build reached ~4107/11883 tasks then failed linking fltmc: distro MinGW libwinpthread requires GetTickCount64, available in upstream kernel32.spec only with export version >= 0x600. Reconfigured the unmodified source with upstream CI-supported DLL_EXPORT_VERSION=0x600 (experimental Vista-era export surface, not a replacement NT6 kernel). Logs preserved. build.sh defaults to 0x600 and stages native host-tools build separately.

Repository note: setup.sh reconstructs the package extraction procedure; its clean-checkout end-to-end run has not yet been verified. Package versions can change with Ubuntu repositories; record downloaded package names for every baseline. The launch script is VM-only, not a bare-metal installer.

### Phase 1 build result
- Completed all 12,026 build tasks with no source modifications.
- Generated a bootable AMD64 `bootcd.iso` (~718 MiB). BIOS El Torito boot entry confirmed.
- SHA-256: `957d7db7c991848c3b53af5607e9ef13865a9802908c04bc41e4d7eb3d82294c`.
- Started isolated QEMU/KVM VM on a new QCOW2 disk, networking disabled. QMP reports running; serial output confirms NT kernel initialization including memory management, HAL and driver shim initialization. Some driver initialization warnings observed.
- Installation, graphical desktop, networking, application compatibility, and hardware compatibility remain unverified.
