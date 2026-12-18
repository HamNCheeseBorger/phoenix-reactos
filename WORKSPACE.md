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

## Verified later checkpoints
The phase-specific reports are authoritative for implementation and exact test evidence. This summary updates the old Phase 1-only status without rewriting the original historical notes.

- Phase 1: AMD64 installation reached desktop; recovery snapshot `phase1-installed` was preserved. [Phase 2 probe](docs/phase2.md).
- Phase 2B: `1a446be35b53f989a38c6cb5cee0a1e71532c6d4`. 15/15 targeted API checks passed. [Details](docs/phase2b.md).
- Phase 3A: `99eb3604d63e60c7ebf974016d9b557011fa8927`. 24/24; baseline Brave distinct direct missing pairs 33 -> 22. [Details](docs/phase3a.md).
- Phase 3B: `acdf3b845979997d84efd96be1ce064b3fa20c90`. 26/26 new plus 24 earlier; 22 -> 18. [Details](docs/phase3b.md).
- Phase 3C: `c0040f4af41d7676562cc887d6569e8bfb2ebf5e`. 38/38 new plus 50 earlier; 18 -> 16. [Details](docs/phase3c.md).
- Phase 3D: `efebf1c1303e810d64b4a46aa6898df880acdb93`. 15/15 new plus 88 earlier; 16 -> 15. [Details](docs/phase3d.md).
- Phase 3E: `bf763cb6b56a3fba109200dd9eaeab4ca1136763`. 40/40 new plus 103 earlier; 15 -> 14. Isolated OVMF/Q35 desktop reached, xHCI/NVMe failed, one visible CPU. [Details](docs/phase3e.md).
- Phase 3F: `7f5f54a10e0ee7fc3678204ec6d07839d10cba88`. 53/53 new plus 143 earlier = 196/196; 14 -> 13. Native restricted loader policy with dependency and forwarder coverage. Original baseline checksum and installed snapshot verified. [Details](docs/phase3f.md).

- Phase 3G: `4bf1465b36bdae29e937ed4d9abc1ad0bd5c50d5`. 68/68 new plus 196 earlier = 264/264; 13 -> 10 distinct direct normal missing Brave pairs. Real legacy page-priority ordering; separate NX test 5/5; no fake mitigation exports. Patch replay matches exact tree `31fbea52f92f26544392fd30e92af2a8a5588969`. [Details](docs/phase3g.md).

- Phase 3H: `b43c1069c3fec19988e57fc7cfd58a34e87c9f62`. 89/89 new plus 264 earlier = 353/353; separate NX rerun 5/5. Static Brave mandatory direct pairs 10 -> 8. Real package identity parsing and classic desktop empty namespace queries, not AppX deployment. All nine patches replay to tree `58933df7a7b399de49bea024141a744523d22cc9`. [Details](docs/phase3h.md).

- Phase 3I: `c43b9aad5b32d4c6c86127d4e2ad97bba13e0f19`. 40/40 new plus 353 earlier = 393/393; 5/5 NX diagnostic rerun. Static Brave mandatory direct pairs 8 -> 7. Native scoped AMD64 extended Winsock resolver, event/callback, deadlines and cancellation lifecycle; real DNS not verified. All ten patches replay to tree `635d37d404d915b27a4ae728e715070a88588286`. [Details](docs/phase3i.md).

No Brave launch, physical hardware deployment, robust SMP, or general security assurance established. See [handoff](docs/HANDOFF.md) for source reconstruction and the next gate; the IDs above are local ReactOS source commits, not harness repository commit IDs.
