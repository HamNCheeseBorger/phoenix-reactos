# Phase 3B — Firmware and processor topology (native AMD64)

## Build and checkpoint

- Source base: `99eb3604d63e60c7ebf974016d9b557011fa8927` (Phase 3A).
- Branch: `phoenix/phase3b-hardware`, commit `acdf3b845979997d84efd96be1ce064b3fa20c90`.
- Patch: [0003-firmware-processor-topology.patch](../patches/0003-firmware-processor-topology.patch).
- Rebuilt both ntoskrnl.exe and kernel32.dll successfully using existing AMD64 Debug build and DLL_EXPORT_VERSION=0x600. 1,269 prior named kernel32 exports retained their original ordinal; added four named exports.
- Live ISO SHA-256: `b0f9331d4dcc702b14c1755c4f34bf78a1b197a739a85c678662c2d3087ba62a`.
- Booted disposable BIOS QEMU/KVM LiveCD with 2 configured vCPUs, 2 GiB RAM, no network and no hard drive. Guest still sees 1 CPU, mask 0x1. Original bootcd checksum verified and phase1-installed snapshot still listed.

## Implementation

- GetFirmwareType: added native query class 90 with the 20-byte V1 layout. During executive initialization, copy firmware mode from loader flags and preserve the loader's boot identifier (which may be zero). No invented boot GUID or boot flags. The BIOS case was verified, UEFI was not. This is not full NT 6.x/10 boot environment conformance.
- GetMaximumProcessorCount and GetMaximumProcessorGroupCount: expose actual current single-group, uniprocessor model. No processor hot-add or SMP claim. Other configurations retain the upstream maximum-count approximation and are not tested.
- GetLogicalProcessorInformationEx: converts the existing kernel core and NUMA records to variable-length Win7-style structures; reports the actual active group mask, and one package for the one visible logical CPU. Fixed AMD64 legacy PRCB topology initialization by setting the current thread-set master to its own PRCB. Unsupported cache query returns ERROR_NOT_SUPPORTED instead of fabricated hardware data. RelationAll covers only currently available relationships; not full Windows topology conformance. Do not generalize this to physical packages on multicore systems or modern extended NUMA relations.
- GetSystemTimePreciseAsFileTime remains unimplemented: its available implementation is a stub or coarse clock alias. Need proper synchronized performance-counter/UTC correlation; do not advertise it as precision support.

## Runtime verification

- [Phase 3B regression source](../tests/phase3b-regression.c) and [guest-written report](../tests/results/phase3b-regression.txt): **26 pass, 0 fail, 0 skip**, 64-bit process.
- Direct native class 90 query and size checking, Win32 firmware error handling, group/CPU count invalid group handling, group/core/NUMA/package size negotiation, tiny-buffer handling, topology record/mask consistency, invalid relationships and explicit unsupported cache queries.
- [Phase 3A rerun](../tests/results/phase3b-phase3a-rerun.txt): **24 pass, 0 fail, 0 skip** on this new kernel. Total 50 passing targeted checks in this VM. No claim of full conformance.

## Brave static re-audit

Same v1.101.63 native x64 EXE/DLL set; [full audit](../tests/results/phase3b-brave-import-audit.txt).

| Metric | Original | Phase 3A | Phase 3B |
| --- | ---: | ---: | ---: |
| Distinct missing normal DLL/export pairs | 33 | 22 | 18 |
| Missing normal export references | 52 | 32 | 28 |
| Missing normal + delay exports in present OS DLLs | 81 | 61 | 57 |
| API-set unresolved references | 30 | 30 | 30 |
| Missing DLL references | 30 | 30 | 30 |

No Brave binaries were executed or uploaded. The static reduction is not application compatibility or security assurance. Native high-resolution time, real working-set info, modern memory-management semantics, native registry, synchronization, loader protection and process mitigations are still open. CDFS hot-swap crash remains open. GPU/network/UEFI and SMP still not verified.

## Next

Investigate kernel working-set queries and legitimate registry options, then precision clock support. Test the confirmed APIs under more hardware configurations before offering a real-hardware install. Keep browser security features genuine and do not bypass sandbox or mitigation checks.
