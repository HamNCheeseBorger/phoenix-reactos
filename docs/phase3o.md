# Phase 3O — AMD64 interrupt clocks and kernel-object identity

Date: 2026-12-19. Parent source: `9f704edaa10456a3de96f725c7661fe7e34828fa`. Source commit `34fcf8bb8703a27d606ebd8d3049f895e0d837e2`, tree `82b529c4ccd002143e74a092f0f7122f80f07628`; [patch 0016](../patches/0016-amd64-realtime-handles.patch). The separate GitHub harness commit is not the source commit.

## Scope and decisions

The three-image Brave audit isolated the remaining API-set contracts for realtime, handles, power and DPI. Implement two genuine contracts now; do not alias the other contracts just to satisfy an export scanner.

- `QueryInterruptTimePrecise` and `QueryUnbiasedInterruptTimePrecise`: a separate kernel clock-interrupt anchor pairs the authoritative interrupt time with the calibrated HAL performance counter, independent of UTC and time adjustment. A sequence brackets each publication and query. Interpolation is in 100 ns units and capped at one interrupt increment minus one. Before calibration, on invalid counter samples or stale anchors, return the actual coarse interrupt clock. The NT5 shared-data ABI does not contain the later sleep-bias field; the two active-state clocks therefore agree apart from normal time progression. There is **no suspend/hibernate accounting** or guarantee across all HALs, CPUs, delayed interrupts or clock changes.
- `CompareObjectHandles`: the kernel resolves both handles using the caller's previous mode and zero requested access, holds object references, compares actual object identity, and releases every acquired reference, including on second-lookup failure. Same and different objects have distinct native statuses; invalid handles return validation failure. Win32 valid true/false outcomes preserve last error, while errors set it. This exposes no kernel address and adds no object rights. Pseudohandles follow the existing object manager; separate file opens are distinct objects, even at the same path. It is not a transactional snapshot of two handles being concurrently closed or reused. Legacy console pseudo-handles are outside the native object table.
- The private `NtPhoenix*` transports and their `Zw` aliases append two system calls. They do not claim Windows native syscall ABI parity. Native clock output is validated with caller-mode probing and SEH. Two exact loader aliases map `api-ms-win-core-realtime-l1-1-1` and `api-ms-win-core-handle-l1-1-0` to System32 kernel32; no wildcard or adjacent contract guessing.
- Power setting APIs remain unresolved: the existing scheme/value implementations are stubs, platform role is unconditional desktop, there is no adequate ACPI firmware role source, and the current CallNtPowerInformation path requires a security review. Phase 3J dealt with real request accounting, not a full power policy API. DPI remains unresolved too.

Public contract references: [QueryInterruptTimePrecise](https://learn.microsoft.com/windows/win32/api/realtimeapiset/nf-realtimeapiset-queryinterrupttimeprecise), [QueryUnbiasedInterruptTimePrecise](https://learn.microsoft.com/windows/win32/api/realtimeapiset/nf-realtimeapiset-queryunbiasedinterrupttimeprecise), [CompareObjectHandles](https://learn.microsoft.com/windows/win32/api/handleapi/nf-handleapi-compareobjecthandles). Implementation is independent, preserving upstream licenses.

## Build and validation

Initial compile failed because NT5 KUSER_SHARED_DATA lacks InterruptTimeBias; fixed with the correct target-layout guard before booting a candidate. No synthetic bias writer or dummy success was introduced. [Build evidence](../tests/results/phase3o-build-evidence.txt).

- Native AMD64 Debug, DLL_EXPORT_VERSION=0x600. Build ntoskrnl, ntdll and kernel32 explicitly; stage a distinct test LiveCD. Candidate `lab/api-live-0zYI2Zhw/phoenix-api-live.iso`, SHA-256 `e026faf0ae9c5525d395f68e889f6b1094cf61b69710e934a0bd6d4af73ae0a7`.
- [PE export and syscall evidence](../tests/results/phase3o-export-evidence.txt): kernel32 1302 -> 1305; ntdll 1833 -> 1837 named exports. Every prior named ordinal offset preserved; native list 306 -> 308 with unchanged prefix.
- [71 new guest checks](../tests/results/phase3o-regression.txt): 20,000 sample loops, 14,496 same-tick advances, no backward or out-of-range observations; elapsed-clock difference with QPC was 10,768 units (1.0768 ms) over the measured wait. Error handling for inaccessible output and flags, pseudo/reopened/zero-access/duplicate/closed handles, refcounts over repeated comparison failures, concurrent independent duplication, actual file objects, static/dynamic/forwarded alias resolution and CWD poison bypass.
- [Loader evidence](../tests/results/phase3o-loader-evidence.txt) is from the actual guest. Test fixtures are synthetic AMD64 PE files, not browser binaries.
- [Static audit](../tests/results/phase3o-brave-import-audit.txt): 21 mapped API-set references, zero missing named exports in mapped hosts, 9 unresolved API-set references vs 12 at 3N. 29 missing normal/delay OS export references, 30 missing-module references and 0 distinct missing direct normal OS pairs remain. The browser was not executed; this is not a readiness percentage.
- [Ordered patch replay](../tests/results/phase3o-patch-replay.txt) reconstructs the exact tree from the pinned upstream revision.

The same ISO passed [all 652 earlier Phase 3A–3N checks](../tests/results/phase3o-earlier-regression.txt), giving **723/723 targeted behavior checks**, plus [5/5 separate NX diagnostic matches](../tests/results/phase3o-nx-rerun.txt). [Preservation evidence](../tests/results/phase3o-preservation.txt) records the original baseline SHA, installed snapshot, read-only QCOW2 integrity and stopped disposable guests.

## Reproduction

On the pinned lab with the local toolchain available, source env.sh, build explicitly, and stage separate guest media:

~~~bash
source env.sh
cmake --build build-amd64 --target ntoskrnl ntdll kernel32 --parallel 6
bash tests/build-api-live.sh
bash tests/fixtures/phase3o/build.sh
~~~

Boot the resulting ISO and fixture floppy in a disposable QEMU/KVM AMD64 guest (-nic none, no hard disk, i440fx BIOS, 1 vCPU, 1 GiB). In the LiveCD desktop, run:

~~~text
cmd /k a:\phx3o.exe a:\phx3o.txt
~~~

Wait for completion and stop the guest before reading the floppy image. Rerun all prior fixtures using the exact same ISO. Preserve the original phase1-installed snapshot and bootcd.iso.

## Limits and next proposed phase

No SMP, suspend/resume, physical hardware, alternate HALs, full power/DPI API sets or Windows ABI parity established. No browser, graphics acceleration, security sandbox or networking readiness claim. Phase 3P should prioritize a genuinely backed, narrowly testable DPI or power subsystem prerequisite, not fake a platform value. Where no honest implementation is possible, retain the blocker and document it.
