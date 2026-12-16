# Phase 3C — Native registry opens and AMD64 working-set snapshots

## Build and checkpoint

- Base: Phase 3B commit `acdf3b845979997d84efd96be1ce064b3fa20c90`.
- Branch `phoenix/phase3c-memory-registry`, commit `c0040f4af41d7676562cc887d6569e8bfb2ebf5e`.
- Patch: [0004-registry-openex-working-set.patch](../patches/0004-registry-openex-working-set.patch).
- Rebuilt ntoskrnl.exe, ntdll.dll, kernel32.dll with existing AMD64 debug toolchain/export version 0x600. Compared kernel32 named export table to Phase 3B (1,273 pre-existing names unchanged, one new); extracted the Phase 3B ntdll from its read-only ISO for comparison (1,814 pre-existing names unchanged, two new). New native syscall appended to NT6 table, leaving the existing syscall indices intact. No full conformance or upstream merge claim.
- Live ISO SHA-256: `a4d1127d2609089c99539bac2667201c24dd3006b1d23ceb35dcdda7879ec9d8`. Booted a disposable, network-disconnected BIOS QEMU/KVM VM with 2 GB RAM, 2 configured vCPUs, no hard disk. The booted kernel remains single-processor. The original boot ISO checksum was reverified and phase1-installed snapshot listed; no changes to the installed guest disk.
- Test media attached at boot. Ejected only the floppy after all reports were flushed, then extracted reports and stopped the disposable VM. No CD hot swap.

## What changed

### Registry

Native NtOpenKeyEx and its user-mode ZwOpenKeyEx alias have a real appended kernel syscall. The old NtOpenKey and extended entry point share the ordinary object-manager open path, preserving caller access mode and handle security. The registry parser honors REG_OPTION_OPEN_LINK for the terminal symbolic link rather than its target. Unsupported bits return STATUS_INVALID_PARAMETER_4. REG_OPTION_BACKUP_RESTORE deliberately returns STATUS_NOT_SUPPORTED until privilege validation and backup/restore access semantics are implemented; it never fakes privileged success. A failed user output write after a successful open closes the created handle. Kernel-driver Zw export not included.

### Virtual memory

Added MemoryWorkingSetExList (native information class 4) and K32QueryWorkingSetEx on AMD64, reusing the PSAPI wrapper. The kernel validates the array size, checks PROCESS_QUERY_INFORMATION for explicit process handles, captures the request in nonpaged storage before attaching to another process, then queries existing PTEs under address-space/working-set locks without paging in missing pages. It writes the captured results back only after detaching and releasing locks. Valid, read/write protection and basic shared/locked/large-page flags are derived from real state where available. Legacy reverse maps count distinct mapped processes, capped to the field width. ARM3 shared PFN counts are an approximation, mapped protection uses the section region or VAD, and full COW/protection overrides, large pages, locked flags, multiple NUMA nodes, concurrent mutation stress and all security edge cases are not conformance-tested. Node zero reflects the current kernel model. Nonpaged snapshots are explicitly capped at 1 MiB; larger callers need batching. Unimplemented memory-information classes now fail rather than return fake success, which is a behavior change that needs additional regression coverage.

## Verification

- [Phase 3C test source](../tests/phase3c-regression.c), [guest report](../tests/results/phase3c-regression.txt): **38 PASS, 0 FAIL, 0 SKIP**.
- Test creates volatile guest registry keys/real symbolic link; zero-option open, alias, access-denied write from query-only handle, invalid options, missing key, actual target traversal and direct link-object REG_LINK data passed. The unsupported privileged-option rejection was verified.
- Test checks reserved, committed untouched, touched, protected, mapped, decommitted and released pages; native class 4, invalid class, malformed length, invalid handle, denied process query via insufficient access handle, and actual touched memory of a disposable suspended child process. Observed RW private flags 0x43, mapped flags 0x8043, remote private flags 0x43.
- [Phase 3B rerun](../tests/results/phase3c-phase3b-rerun.txt): 26/26 passed, [Phase 3A rerun](../tests/results/phase3c-phase3a-rerun.txt): 24/24 passed. **88 targeted checks passed on this kernel.**
- The debug serial log remained local. No bugcheck/assertion observed in the completed run. Not a general stability guarantee.

## Brave target

Same native x64 v1.101.63 binary set; [audit](../tests/results/phase3c-brave-import-audit.txt).

| Static metric | Original | Phase 3A | Phase 3B | Phase 3C |
| --- | ---: | ---: | ---: | ---: |
| Distinct missing normal DLL/export pairs | 33 | 22 | 18 | 16 |
| Missing normal export references | 52 | 32 | 28 | 24 |
| Missing normal + delay exports in present OS DLLs | 81 | 61 | 57 | 53 |
| Unresolved API-set references | 30 | 30 | 30 | 30 |
| Missing DLL references | 30 | 30 | 30 | 30 |

This direct-import audit does not establish transitive dependencies, forwarded exports, dynamic calls, security mitigation support or app runtime. Brave was not launched. No proprietary binaries uploaded.

Remaining normal pairs: kernel32 DiscardVirtualMemory, GetPackagePathByFullName, GetPackagesByPackageFamily, GetProcessInformation, GetProcessMitigationPolicy, GetSystemTimePreciseAsFileTime, PowerClearRequest, PowerCreateRequest, PowerSetRequest, PrefetchVirtualMemory, SetDefaultDllDirectories, SetProcessInformation, SetProcessMitigationPolicy, SetThreadInformation, WerRegisterRuntimeExceptionModule; ws2_32 GetAddrInfoExCancel.

## Next

Phase 3D: investigate actual precision-time correlation, memory prefetch/discard and process/thread information semantics. Defer security-sensitive exports until the implementation enforces the correct mitigations, not just reporting success. WaitOnAddress/wake correctness, CDFS media-change crash, full SMP/UEFI, graphics and network drivers remain open.
