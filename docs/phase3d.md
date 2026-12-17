# Phase 3D: native AMD64 precise UTC clock
Date: 2026-12-17
Parent: c0040f4af41d7676562cc887d6569e8bfb2ebf5e (Phase 3C)
Source: efebf1c1303e810d64b4a46aa6898df880acdb93
Patch: patches/0005-amd64-precise-clock.patch

## Implementation
- Correlate the kernel's authoritative coarse UTC FILETIME with the AMD64
  HAL performance counter at each full kernel clock tick.
- Protect the anchor and counter against inconsistent concurrent snapshots
  with an interlocked sequence. Interpolate in 100-ns units within the next
  coarse tick; reject stale anchors after a coarse clock change and fall back
  on invalid counters. Respect the kernel's current tick adjustment.
- Append Phoenix-specific NtQuerySystemTimePrecise and ZwQuerySystemTimePrecise
  native entries plus the existing GetSystemTimePreciseAsFileTime API for the
  0x600 AMD64 build. The private native syscall is not a claim to match
  Microsoft's syscall ABI or numbering.
- Validate output address range and catch inaccessible output buffer faults.
  First runs exposed a bogus success-range exception status from the
  AMD64 GCC PSEH accessor (0x00900000 for PAGE_NOACCESS); the final handler
  maps faults in this narrowly scoped output probe/copy to ACCESS_VIOLATION.
  Existing global SEH behavior is not fixed by this change.
- No new memory manager, package manager, DLL search policy, networking or
  physical drivers were implemented in this patch.

## Build and static results
Rebuilt ntoskrnl, ntdll and kernel32 with project-local toolchain; independent
BIOS live image built using tests/build-api-live.sh.
Final candidate ISO: lab/api-live-B0pXpzkj/phoenix-api-live.iso
SHA-256: 45165d866af14a6a3216c02836c17503a69010035a024de294548623976711dd

Export ordinals: all 1274 prior kernel32 and 1816 prior ntdll named exports
unchanged. New names: GetSystemTimePreciseAsFileTime, NtQuerySystemTimePrecise,
ZwQuerySystemTimePrecise.
Brave v1.101.63 three-file static audit (native AMD64):
- Distinct normal missing DLL/function pairs: initially 33, Phase 3C 16,
  Phase 3D 15.
- Normal missing import references: Phase 3C 24, Phase 3D 23.
- All missing exports of present OS DLLs, normal plus delay: 53 -> 52.
- API set unresolved 30 references and missing module 30 references unchanged.
No Brave execution or browser compatibility claim.

## Runtime validation scope
Disposable QEMU/KVM BIOS LiveCD, host CPU, 2 configured vCPUs, 2 GiB, no NIC,
no installed or host disks; test floppy carries x64 regression executables.
Cross-CPU behavior, system clock adjustment, actual sub-microsecond UTC
accuracy, sleep/resume, long-duration drift, non-TSC timers and physical
Dell hardware are not established by the tight-loop test. The fallback is
coarse UTC if the counter/anchor cannot be used. This is a measured
interpolation implementation, not proof of the Windows accuracy guarantee.

Initial and second failures saved in tests/results/phase3d-initial-regression.txt
and tests/results/phase3d-second-regression.txt; final results follow below.

See docs/hardware-dell-precision-7730.md for the future bare-metal plan.

## Final runtime results
Final live image successfully booted to the ReactOS desktop on 2026-12-17.
- Phase 3D: 15/15 pass, 0 fail.
- Phase 3C rerun: 38/38 pass, 0 fail.
- Phase 3B rerun: 26/26 pass, 0 fail.
- Phase 3A rerun: 24/24 pass, 0 fail.
- Total: 103/103 checks across the four Phase 3 suites.
- 15,847 of 20,000 same-coarse-tick pairs advanced; no observed backward
  timestamps or out-of-range readings in that loop.
- 250 ms sleep test: interpolated UTC delta 244.7181 ms, counter delta
  246.3486 ms. Difference 1.6305 ms (not UTC absolute accuracy).
- Only one logical CPU was visible to the guest, despite two configured
  vCPUs. Cross-CPU test was not applicable; SMP remains an open gate.
- Correct ACCESS_VIOLATION (0xc0000005) for null, kernel-range and
  PAGE_NOACCESS test buffers.
- Floppy ejected before extracting reports; disposable VM stopped. Original
  Phase 1 bootcd SHA-256 verified and phase1-installed snapshot preserved.

Reports: tests/results/phase3d-regression.txt,
phase3d-phase3a-rerun.txt, phase3d-phase3b-rerun.txt,
phase3d-phase3c-rerun.txt, phase3d-brave-import-audit.txt.

## Suggested next gate
Phase 3E: genuine memory reclamation for DiscardVirtualMemory and loader
search-policy semantics for SetDefaultDllDirectories where feasible. Avoid
success stubs, fake prefetch, and falsely advertising security mitigations.
Separately prepare a virtual UEFI, NVMe, and SMP test matrix for the Precision
7730 before any deployment.
