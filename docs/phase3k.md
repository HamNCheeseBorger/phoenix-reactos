# Phase 3K — native file-backed section-cache prefetch

## Objective and provenance

Implement a scoped native AMD64 PrefetchVirtualMemory path without faking success, reading a target virtual address, locking its working set, or bypassing memory protection. The public contract is described in [Microsoft Learn: PrefetchVirtualMemory](https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-prefetchvirtualmemory) and [range entries](https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/ns-memoryapi-win32_memory_range_entry). The existing ReactOS section cache supplies the paging I/O mechanism. No proprietary components or private source used.

- Parent source commit: c527007b147844d5ba5f22621daab4656a275086 (Phase 3J).
- Source branch: phoenix/phase3k-section-prefetch; commit ae5ae46929a44dd8136dec8854df8b49d5e664df; tree 6e25d0db67495fce542bf250cbde63f167d1241b.
- Ordered patch: [0012-amd64-section-prefetch.patch](../patches/0012-amd64-section-prefetch.patch); [exact twelve-patch replay](../tests/results/phase3k-patch-replay.txt).
- Changed: ntoskrnl/mm/section.c, ntoskrnl/include/internal/napi.h, ntoskrnl/include/sysfuncs.h, dll/ntdll/def/ntdll.spec, dll/win32/kernel32/client/virtmem.c and kernel32.spec.

## Implementation and safety

The Win32 API accepts the standard four-argument calling layout; the kernel transport is the explicitly private NtPhoenixPrefetchVirtualMemory syscall (with Nt/Zw NTDLL exports), appended to the experimental NT6 service table, not a claim of the native Windows NtSetInformationVirtualMemory ABI. No public SDK declaration was added. Only native AMD64 NT6 export builds expose the Win32 and private NTDLL APIs.

Validate handle access via ObReferenceObjectByHandle with PROCESS_VM_READ, capture the caller's array under SEH, check flags/count, normalize ranges to pages using checked bounds, cap 64 ranges and 8 MiB total normalized size (overlaps count separately), and limit to four in-flight calls. Under the target address-space lock, require each normalized range to be inside one readable legacy MM datafile section view; reject guard/no-access/unsupported protections, non-user addresses, private ARM3 pages, pagefile-backed and image sections, and unmapped or cross-view ranges. Snapshot offsets and take one segment reference for each complete plan before releasing the address-space lock. The reference preserves the section/file's lifetime even if views are concurrently unmapped; no target user memory is read or mapped by this service. Cross-process requests use target VADs, not a user VA read or attachment. The captured range plan is advisory and not a pin or guarantee that the view remains mapped.

The actual work uses the existing MmMakeSegmentResident path. The new ExactRange parameter selects page-exact read ranges for the hint; all inherited callers retain their earlier behavior. The routine allocates physical pages through the normal MM consumer, issues paging I/O via IoPageRead, and installs the resulting clean pages in the section page table with share count zero. The file is acquired exclusively in the same order as the existing section demand-read path; no address-space lock is held across filesystem I/O. Require the requested complete file pages to be within valid data length under that lock. This deliberately avoids the inherited partial-VDL path. Pages are not inserted in the requesting process's working set, and no ordinary process memory read is used to simulate prefetch. Already cached pages need no extra read. The normal page trimmer is free to reclaim pages at any time. Release segment refs, pools, process ref and in-flight slot on completion/failure.

This is a synchronous, advisory, bounded data-file implementation, not a full prefetch contract. A fault or I/O failure in a later valid range may leave previously completed ranges cached; no atomic cache rollback is promised. Range shape, mapping and protection validation occurs before I/O; VDL validation occurs under file lock per range. Reentrant/concurrent demand paging, trim and unmap use inherited MM primitives; extensive race stress and SMP remain unverified. The driver-facing MmPrefetchPages routine and private ARM3/pagefile/image prefetch remain unimplemented. No file modification, hardware prefetch instruction or promise of system speedup is made.

## Build and test

Existing local Linux Mint toolchain, GCC 13-posix and QEMU 8.2.2. From 3J, explicitly rebuild all changed binary targets before staging:

    source env.sh
    cmake --build build-amd64 --target ntoskrnl ntdll kernel32 --parallel 2
    bash tests/fixtures/phase3k/build.sh
    JOBS=2 bash tests/build-api-live.sh
    bash tools/verify-patch-replay.sh 6e25d0db67495fce542bf250cbde63f167d1241b

Incremental build linked first attempt, with inherited warnings. Candidate ISO (local only): lab/api-live-UKSZJ2bC/phoenix-api-live.iso, SHA-256 d0aca54ebff504af96a09b2906c3ce7ba7e551523d3e195ebe278b889e09fcb8. BIOS pc-i440fx-8.2/KVM, host CPU, 1 visible vCPU, 1024 MiB RAM, read-only CD, VGA std, no NIC or hard disk, separate writable FAT12 floppy, bounded number of concurrent guests due host memory usage. No optical swaps; reports extracted only after guest termination.

The fixture generates a cold 192 KiB data file of deterministic page patterns. Native PE32+ test maps independent file offsets, dynamically resolves PrefetchVirtualMemory, the private native syscall, and K32QueryWorkingSetEx. Run at guest desktop:

    cmd /k a:\phx3k.exe a:\phx3k.txt

Wait for the command prompt, stop the VM, extract PHX3K.TXT with mcopy, and capture only the bounded PHX prefetch lines from the guest serial debug log. The latter directly inspect real MM section entries before/after I/O without inspecting host or personal memory. Five observed requests:

| Requested pages | Cached before | Cached after | Status |
| ---: | ---: | ---: | --- |
| 2 | 0 | 2 | Success |
| 3 | 0 | 3 | Success |
| 2 | 2 | 2 | Success, repeat |
| 3 | 3 | 3 | Success, repeat |
| 1 | 0 | 1 | Success, separate child process |

Six cold pages loaded in total. Separate working-set queries prove each requested target VA remains unmapped until actual user reads; deterministic data verifies nonzero file mapping offsets and content integrity. The rejected mixed valid/unsupported array did not populate the first range (its subsequent valid request was observed cold). The private log emits at most 64 request lines under normal usage, no file name/VA/PID.

## Results

- [Native regression](../tests/results/phase3k-regression.txt): 49/49 checks pass, zero failures/skips. Native exports, real cache behavior, malformed pointers/counts/flags/size/ranges, handle permissions, unsupported backing, no-access protection, multi-range and repeated hints, ordinary read and data integrity, actual remote process range and process exit.
- [Kernel cache evidence](../tests/results/phase3k-section-cache-evidence.txt): all five lines exactly as emitted from section.c; six new cache pages, five warm pages reused; no target VA fault-in.
- [Prior suites A–J rerun](../tests/results/phase3k-earlier-regression.txt): 439/439 passed; combined 488/488 targeted behavioral checks. [Separate NX diagnostic](../tests/results/phase3k-nx-rerun.txt): 5/5 matches. All seven diskless disposable guests stopped.
- [Export ordinal comparison](../tests/results/phase3k-export-comparison.txt): all 1294 old kernel32 and 1826 old NTDLL named ordinals unchanged; kernel32 one additional export (ordinal 1295), NTDLL two appended private exports (1827 and 1828). NTDLL baseline extracted read-only from the exact 3J ISO.
- [Brave audit](../tests/results/phase3k-brave-import-audit.txt): direct missing normal OS DLL/function pairs 4 -> 3; normal references 8 -> 6 and all existing-OS-DLL missing normal+delay references 37 -> 35. API-set unresolved references 30 and missing-module references 30 unchanged. No Brave execution or browser security compatibility claimed.
- Original baseline bootcd SHA-256 verification passed before and after the build; phase1-installed recovery snapshot still exists. Clean source checkout; no host disk, bootloader, installed guest or PhoenixXP64 changes.

## Next gate and rollback

Remaining direct normal pairs: GetProcessMitigationPolicy, SetProcessMitigationPolicy, WerRegisterRuntimeExceptionModule. Suggested 3L: audit actual process mitigation enforcement paths and only expose verified supported policy fields with real enforcement and negative tests; do not fake security reporting or relax browser sandboxing to advance a counter. If enforcement cannot safely be implemented yet, defer and investigate a narrower WER or virtual hardware gate. Modern graphics, NVMe, xHCI, SMP and network/security gates remain substantial.

Retain the previous exact 3J ISO/source tree; use a separate branch/worktree for rollback rather than reset active work. Do not deploy this incremental candidate on physical hardware, enable networking, or change the installed recovery snapshot.
