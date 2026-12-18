# Phase 3J — kernel-owned power request lifecycle (2026-12-18)

## Objective and provenance

Implement the observable request-object portion of the documented PowerCreateRequest, PowerSetRequest and PowerClearRequest APIs on native AMD64 rather than add success stubs. This removes three ordinary import blockers from the same pinned Brave x64 inventory. It does not implement automatic suspend or monitor power transitions.

- Parent source commit: c43b9aad5b32d4c6c86127d4e2ad97bba13e0f19 (3I).
- Source branch: phoenix/phase3j-power-request.
- Candidate source commit: c527007b147844d5ba5f22621daab4656a275086; source tree: 91e5542bcfd2d7e0932d38e2eb732b0207b362cf.
- Patch: [0011-amd64-power-request.patch](../patches/0011-amd64-power-request.patch). [Exact eleven-patch replay](../tests/results/phase3j-patch-replay.txt).
- Changed: ntoskrnl/po/power.c, dll/win32/kernel32/client/power.c, dll/win32/kernel32/kernel32.spec, sdk/include/reactos/phoenix_power.h.

Public contract references: Microsoft Learn [PowerCreateRequest](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-powercreaterequest), [PowerSetRequest](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-powersetrequest), [PowerClearRequest](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-powerclearrequest). Independent implementation from these contracts and existing ReactOS Object Manager and power manager code. No Windows binary or private source incorporated.

## Design

The kernel registers a non-waitable PowerRequest Object Manager type in power initialization phase 1; it owns each captured UTF-16 reason and two unsigned per-object reference counts (display and system required). The create API returns an ordinary typed kernel handle; user input is captured before publication. An object-global spin lock protects a bounded list, per-object counters and 64-bit aggregates. Set increments; Clear decrements and rejects underflow. Reaching zero for one object does not cancel a request owned by another object. The final Object Manager delete callback removes the object and retires its outstanding counts; duplication, close, and process exit use normal Object Manager lifetime rules. An in-flight reference can delay final cleanup until dereferenced. No user pointer is accessed under the lock.

Private information levels 0x50485801–04 transport create, action, query-by-handle and query-current-session through NtPowerInformation; these are Phoenix-specific, intentionally **not** claims of compatibility with the undocumented Windows native power-request information-level ABI. The public SystemExecutionState query (16) reports aggregate ES_DISPLAY_REQUIRED/ES_SYSTEM_REQUIRED derived from these request objects. The private session query restricts enumeration to the creating process's session (not caller-specified sessions); the handle snapshot requires query access, mutation requires modify access, and mismatched object types fail. There is no public arbitrary-process reason enumeration.

The simple reason has a bounded 255-character payload plus terminator. Empty, unterminated, invalid-version or invalid-flag reasons are rejected; detailed resource reasons, away mode and execution-required requests explicitly fail as unsupported. At most 4096 live request objects are allowed globally; count overflow is rejected. This is an experimental global resource guard, not a Windows-compatible per-process quota or abuse-prevention policy. Kernel/user boundary captures and copies are SEH guarded. The standard Win32 exported calling ABI accepts the request-type DWORD; public ReactOS SDK declarations have not been added. Existing kernel32 ordinals remain stable.

## Build and runtime validation

From the verified 3I baseline, explicitly build the changed targets before staging:

    source env.sh
    cmake --build build-amd64 --target kernel32 ntoskrnl --parallel 6
    bash tests/fixtures/phase3j/build.sh
    bash tests/build-api-live.sh
    bash tools/verify-patch-replay.sh 91e5542bcfd2d7e0932d38e2eb732b0207b362cf

Incremental build succeeded; upstream unused-function warnings remain. The first fixture compile warned that the CHECK macro shadowed the local ok variable; fixed before executing any test. No source rebuild was required for the corrected fixture. Candidate ISO is local only: lab/api-live-XqBwzRma/phoenix-api-live.iso, SHA-256 913905aade35d67536d932b6201143eb8750c2287e25c9f4e0f4d81d07a80b2f.

QEMU/KVM, BIOS pc-i440fx-8.2, host CPU, 1 vCPU, 1024 MiB, VGA std, -nic none, no hard disk, readonly LiveCD, each suite on a cloned writable FAT12 floppy attached at boot. Native PE32+ fixture dynamically resolves the three Win32 symbols and NtPowerInformation. At the desktop run:

    cmd /k a:\phx3j.exe a:\phx3j.txt

Wait for COMPLETE and the command prompt; stop the guest or eject floppy before extracting with mcopy. The new report was briefly inspected read-only while the guest was idle before stopping; authoritative archived report was extracted after QMP quit. Do not repeat mounted-media reads in future runs.

## Results

- [Native guest report](../tests/results/phase3j-regression.txt): 46/46 passed, zero skips/failures. Parameter and inaccessible-pointer errors, retained reason snapshot, nested set/clear, independent object aggregation, unsupported requests, underflow, stale and wrong-type handles, query-only handle access, duplicate ownership, 400 balanced operations across four threads, child-process exit with outstanding request, and native output-length/parameter rejection.
- [Prior suite reruns A–I](../tests/results/phase3j-earlier-regression.txt): 393/393 passed; combined 439/439 targeted behavioral checks. [Separate NX diagnostic](../tests/results/phase3j-nx-rerun.txt): 5/5 matches. All six diskless disposable guests stopped.
- [Export comparison](../tests/results/phase3j-export-comparison.txt): 1291 -> 1294 kernel32 named exports; previous name indices and actual ordinals preserved. New ordinals 1292–1294.
- [Brave export inventory](../tests/results/phase3j-brave-import-audit.txt): 7 -> 4 distinct unresolved normal direct DLL/function pairs; 11 -> 8 normal missing references; present-OS-DLL normal + delay missing references 40 -> 37. API-set unresolved and missing-module references remain 30 each. This is not a browser launch or compatibility claim.
- Original baseline bootcd SHA-256 verification passed before and after the build; phase1-installed recovery snapshot still exists. Source worktree clean. No host disk, bootloader, installed guest or PhoenixXP64 changes.

## Open boundaries and next phase

No automated monitor-off, idle sleep, away-mode, physical suspend/resume or power policy consumer is implemented; the request counts and execution-state flags are genuine, but setting a request does not currently inhibit hardware sleep. The inherited thread execution-state pathway is separate and not included in the new aggregate. No change to winlogon, screensaver or explicit shutdown paths; in particular never bypass secure locking to emulate display inhibition. Detailed localized reasons, native Windows info-class parity, inheritance/duplication across multiple sessions, quota exhaustion and SMP stress remain unverified. The single-vCPU regression covers concurrent threads, not physical multicore correctness. No real hardware tested or network enabled.

Remaining normal direct pairs: GetProcessMitigationPolicy, SetProcessMitigationPolicy, PrefetchVirtualMemory, WerRegisterRuntimeExceptionModule. Suggested Phase 3K: investigate actual memory prefetch in ntoskrnl/MM (the inherited MmPrefetchPages is unimplemented); only add an export if meaningful, bounded, observable behavior can be established. Otherwise defer or do a hardware bring-up gate. Mitigation and WER require genuine enforcement/dispatch semantics; do not fake success, weaken sandboxing, or bypass security. Revisit real power policy and user-facing inspection tools once storage/SMP, ACPI and idle policy are available.

Rollback: select previously verified source commit/tree via a separate branch or worktree and use the retained 3I ISO; do not reset a developer's active branch or overwrite baseline/recovery media.
