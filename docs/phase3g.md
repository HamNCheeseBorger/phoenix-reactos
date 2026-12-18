# Phase 3G — native AMD64 page priorities and process information

Date: 2026-12-17. Status: verified narrow native AMD64 implementation, not full Windows parity.

## Checkpoint

- ReactOS parent source commit: 7f5f54a10e0ee7fc3678204ec6d07839d10cba88 (3F).
- Source commit: 4bf1465b36bdae29e937ed4d9abc1ad0bd5c50d5; tree: 31fbea52f92f26544392fd30e92af2a8a5588969.
- Local branch: phoenix/phase3g-page-priority. These are source-checkout IDs, not harness GitHub IDs.
- [Patch 0008](../patches/0008-amd64-page-priority.patch): 11 files, 488 insertions, 1 deletion. AMD64-gated native implementation.
- Candidate local ISO: lab/api-live-ieWtE0Bx/phoenix-api-live.iso, 753926144 bytes, SHA-256 66b765f0019df23797cb61c171928cb4dfe8748f90eff646e33278f25d53679e. It is not distributed in this repository.
- Baseline bootcd checksum verified; recovery snapshot phase1-installed preserved. Source working tree clean. All disposable test guests stopped; no disk or NIC attached.

## Design and source map

| Files | Responsibility |
|---|---|
| sdk/include/ndk/pstypes.h; ntoskrnl/include/internal/ps.h | AMD64 process/thread fields, atomic loads, zero sentinel (normal process default; inherit process for thread). Explicit priorities 1–5 only. |
| ntoskrnl/include/internal/ps_i.h; ntoskrnl/ps/query.c | Native ProcessPagePriority (39) and ThreadPagePriority (24) query/set. Fixed ULONG payload, size/range/alignment/probing, object references and access checks, no successful unsupported operations. |
| ntoskrnl/mm/freelist.c; ntoskrnl/include/internal/mm.h; ntoskrnl/mm/balance.c | Ordered legacy MC_USER page list with priority buckets, bounded traversal and per-bucket FIFO rotation under PFN lock. New file-backed pageable user allocations consult the effective process/thread setting. Attached worker uses target process default. Lower buckets are traversed first by MmTrimUserMemory. |
| dll/win32/kernel32/client/{proc,thread}.c; sdk/include/psdk/processthreadsapi.h; dll/win32/kernel32/kernel32.spec | Four public wrappers. ThreadMemoryPriority/ProcessMemoryPriority get/set; ProcessMachineTypeInfo get on native AMD64 via IsWow64Process2, requiring full query permission. Other classes fail; no fake power or dynamic-code policy success. |

The page-priority setting is advisory, not a guarantee of residence or immediate eviction. Existing pages are not retroactively reprioritized; shared cached pages retain their allocation priority. An explicit thread override (including normal priority) remains explicit if the process default changes. Only legacy MC_USER pageable user allocations are covered, not all ARM3 private/shared or working-set paths. Correctness under sustained reclamation pressure or SMP remains unverified. Debug allocation evidence is capped at 32 low-priority entries.

The native query code must accept either full or limited query access to the corresponding object, without accepting a handle with neither. Setters require their set rights. The final correction specifically retries object reference acquisition with full query permission only on access denied for limited query. This preserves old handle compatibility without bypassing validation.

Public specification references: [SetThreadInformation](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-setthreadinformation), [SetProcessInformation](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-setprocessinformation), [GetProcessInformation](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-getprocessinformation), [MEMORY_PRIORITY_INFORMATION](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/ns-processthreadsapi-memory_priority_information). Scope is deliberately narrower than the whole Windows contract.

## Build and reproduce

Same Phase 1 toolchain: project-local Ubuntu 24.04 packages, GCC/MinGW-w64 13, CMake/Ninja, AMD64 Debug and DLL_EXPORT_VERSION=0x600. From a reconstructed source checkout follow [handoff](HANDOFF.md), preserving baseline before rebuilding. Incremental candidate build targets were ntoskrnl, ntdll and kernel32; stage from existing boot graft list. The fixture build makes a unique FAT12 floppy with two native tests and independently generated data files.

```bash
source env.sh
cmake --build build-amd64 --target ntoskrnl ntdll kernel32 --parallel 6
bash tests/build-api-live.sh
bash tests/fixtures/phase3g/build.sh
bash tools/verify-patch-replay.sh 31fbea52f92f26544392fd30e92af2a8a5588969
```

The replay utility uses an isolated temporary Git index. [Verified output](../tests/results/phase3g-patch-replay.txt): ordered patches 0001–0008 reproduce the exact tree; this does not claim reproduction of byte-identical ISOs on a fresh host.

Test configuration: QEMU 8.2 / KVM, pc-i440fx-8.2, -cpu host, -smp 1, 2048 MiB RAM, BIOS, -nic none, -vga std, IDE read-only LiveCD, FAT12 floppy A at boot, no hard disk. Use serial debug logs, QMP and the safety guidance in tests/README.md. Separate boots for 3A–3E, 3F, and 3G. After desktop, run cmd /k a:\phx3g.exe a:\phx3g.txt; after COMPLETE run a:\phxnx.exe a:\phxnx.txt. Eject before using mcopy on the host. Do not hot-swap optical media.

## Evidence and failures retained

| Suite | Pass | Fail | Skip |
|---|---:|---:|---:|
| 3A | 24 | 0 | 0 |
| 3B | 26 | 0 | 0 |
| 3C | 38 | 0 | 0 |
| 3D | 15 | 0 | 0 |
| 3E | 40 | 0 | 0 |
| 3F | 53 | 0 | 0 |
| 3G | 68 | 0 | 0 |
| Total | 264 | 0 | 0 |

[Core 3G guest report](../tests/results/phase3g-regression.txt) and [3A–3F same-candidate reruns](../tests/results/phase3g-earlier-regression.txt). Tests include defaults, inheritance and override, separate suspended child process, invalid lengths/addresses/handles, read/write page protection, access-rights restrictions and unsupported information classes. Real mapped file page faults exercised both a low-priority process and a lower-priority thread. [Final serial evidence](../tests/results/phase3g-allocation-trace.txt) records 16 priority-2 and 16 priority-1 allocations; at priority-1 insertion, first=1, last=5, while 24680 normal pages remain. This demonstrates ordered insertion, not proof of actual eviction order under stress.

- Initial candidate: last-chance kernel access violation on null pointer probing, after real allocation trace. [Fault](../tests/results/phase3g-initial-fault.txt) and [allocation trace](../tests/results/phase3g-initial-allocation-trace.txt). Corrected with explicit user-range/alignment checks and inline protected probe/copy. Initial guest report was empty, not counted.
- Second candidate: [62 pass, 2 fail](../tests/results/phase3g-second-regression.txt) (legacy child process handle lacked newer limited-query bit). [Allocation trace](../tests/results/phase3g-second-allocation-trace.txt). Corrected full-query fallback and added further invalid-pointer and query-access tests. Final 68/68.
- Final test fixture binaries are not distributed; source and build script are versioned.

## DEP/NX diagnostic (separate, not counted in the 264)

[Probe source](../tests/phase3g-nx-probe.c) and [report](../tests/results/phase3g-nx-probe.txt). Current AMD64 NX machinery enabled; GetSystemDEPPolicy returned 2 (OptIn). Sacrificial child cases: executable RX page returned 42; RW private page, executable-to-RW transition, read-only file-backed view and image read-only data all raised expected execute AV (handler exit 0xe0). Five expected outcomes, no mismatches. This is a useful observed enforcement result for those mappings on this configuration only.

The investigation found existing legacy ProcessExecuteFlags bookkeeping and AMD64 hardware NX/PTE machinery, but not sufficient verified per-process mitigation enforcement, remote query semantics, irreversible policy behavior or full coverage. GetProcessMitigationPolicy and SetProcessMitigationPolicy remain deliberately unexported; do not expose the upstream success stubs or claim policy parity, browser sandbox safety or a secure OS. See [GetProcessMitigationPolicy](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-getprocessmitigationpolicy).

## Brave import inventory and next gates

Identical reference application files from the [Brave audit](brave-x64.md). [Static 3G audit](../tests/results/phase3g-brave-import-audit.txt). kernel32 named exports 1279 -> 1283; all existing named ordinals preserved. ntdll named exports unchanged at 1826. Direct normal unresolved references 19 -> 14; distinct DLL/function pairs 13 -> 10 (initial 33). All normal + delay unresolved references to present DLLs 48 -> 43. API-set unresolved and missing-module references both remain 30 each. Static export coverage is not browser readiness.

Next proposed 3H: investigate PrefetchVirtualMemory and underlying Mm section/private memory fault/prefetch paths, or implement honest package identity queries where the object model supports their documented negative contract. Prefer a focused behavior-tested change. Also plan a dedicated page-pressure/SMP regression before expanding this advisory policy. Remaining mandatory API groups: mitigation policy, prefetch, package identity, power requests, Winsock cancellation and WER. A distinct security and runtime gate is required before real browser use. AMD64 SMP, NVMe, xHCI, modern GPU/network drivers, WOW64, and the Dell physical target are still separate gates; do not deploy on physical hardware yet.

Rollback: use prior verified 3F source branch/patch sequence 0001–0007 (tree 3d99cd9399791bbe3ed57cdd71693651974ad840), prior candidate ISO or pristine installed recovery snapshot; never reset a dirty source or overwrite baseline data.
