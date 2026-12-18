# Phase 3L — actual native AMD64 process mitigation subset

## Objective and provenance

Expose only policy behavior actually enforced by the experimental native x64 kernel. The public ABI is based on [GetProcessMitigationPolicy](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-getprocessmitigationpolicy), [SetProcessMitigationPolicy](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-setprocessmitigationpolicy), [DEP policy](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-process_mitigation_dep_policy) and [system call disable policy](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-process_mitigation_system_call_disable_policy). Independent implementation with existing ReactOS primitives; no proprietary source or binaries.

- Parent source: ae5ae46929a44dd8136dec8854df8b49d5e664df (3K).
- Source branch: phoenix/phase3l-process-mitigation; commit 0ed04a46266a8378cdcadd221a0a576d911a6c98; tree 8e91511e41d428bb4ed328646420a36d187ebc38.
- Ordered patch: [0013-amd64-process-mitigation.patch](../patches/0013-amd64-process-mitigation.patch); [exact thirteen-patch replay](../tests/results/phase3l-patch-replay.txt).
- Changed: ntoskrnl/ps/query.c, ke/amd64/traphandler.c, ke/amd64/usercall.c, internal/napi.h, sysfuncs.h, SDK private reactos/phoenix_mitigation.h, NTDLL spec, kernel32/client/dep.c and kernel32.spec.

## Implementation and limits

Public APIs use the native Win32 ABI (SIZE_T byte length); oversized lengths are rejected before conversion into the explicitly private five-argument NtPhoenixProcessMitigation transport. Nt/Zw exports appended; not the Windows ProcessMitigationPolicy information-class ABI. Native AMD64 only, NT6 export table configuration. No public SDK declaration added.

DEP (policy 0): the existing AMD64 boot requires NX and enables EFER.NXE. Query verifies the CPU feature and actual EFER.NXE, then reports enabled, non-emulated, permanent DEP; all padding initialized. AMD64 PTE paths enforce NX independently of legacy ProcessExecuteFlags. The newer API refuses all DEP setters; it cannot truthfully change immutable native AMD64 enforcement. The separate five-case guest execution diagnostic checks RX success and instruction-fetch failure on RW, protection-toggled RW, file-backed and image data. Legacy DEP APIs were not changed.

Win32k system-call disable (policy 4): the only accepted enforcement bit is DisallowWin32kSystemCalls. A process starts with zero state. Atomic bit set in unused, zero-initialized AMD64 EPROCESS.Spares[0] is one-way for that process's lifetime. No allocation, PID-indexed registry or writable user-mode security state. Repeated enable succeeds; zero before enable is a no-op, zero after enable returns access denied. Audit and reserved bits are explicitly rejected. Only current-process pseudo handle accepted by the native setter. Query requires a real PROCESS_QUERY_INFORMATION reference to a process object, including remote process queries; release before copying output. Unsupported policies (ASLR, dynamic code, CFG, strict handles, binary signatures, options mask, etc.) return failure; no success stubs.

Native AMD64 user syscall handler checks the decoded Win32k table index before descriptor lookup, GUI conversion or GDI batch processing. A later blocked dispatch returns STATUS_ACCESS_DENIED without entering Win32k. A callback-return GDI batch flush is also gated if the process becomes restricted during the callback. Ordinary NT kernel dispatch is unaffected. This is a scoped mitigation of user-mode Win32k syscall dispatch, not a complete sandbox or restriction on cooperating processes, kernel calls or operations already in flight when the policy is set. No create-process mitigation attribute, inheritance, audit-mode support, Windows-exact exception/status parity for every restricted USER/GDI API, or SMP/in-flight stress claim. Apply before any untrusted code; not intended to keep an existing GUI usable.

Buffer validation checks fixed exact sizes, user range and four-byte alignment before probing. Reuses the previously exercised 3G fixed ULONG inline SEH read helper and introduces a protected inline fixed-width output probe and copy. In particular, the prior out-of-line ProbeForWrite can escape caller SEH on AMD64 GCC when raising alignment faults. First fixture lacked USER32 callback initialization and exited without a summary; next run reached malformed-pointer testing and exposed a kernel debugger alignment exception. Corrected both initialization and native buffer validation, and added aligned inaccessible and cross-page DEP output tests. A later candidate passed buffer validation but failed three raw-dispatch result checks: the compiler eliminated a write to Rax in the computed syscall stack frame. The dispatcher now returns a dedicated denial target (machine code returns 0xc0000022 directly), avoiding that dead store. Failed preliminary runs are not counted.

## Build and test

Linux Mint project-local MinGW GCC 13-posix, QEMU 8.2.2. Explicitly rebuild all changed targets and produce separate live ISO:

    source env.sh
    cmake --build build-amd64 --target ntoskrnl ntdll kernel32 --parallel 6
    bash tests/fixtures/phase3l/build.sh
    bash tests/build-api-live.sh
    bash tools/verify-patch-replay.sh 8e91511e41d428bb4ed328646420a36d187ebc38

Final candidate: lab/api-live-5oxDqu5g/phoenix-api-live.iso; SHA-256 193d5c88ed5d480ed08158465942b2bc52a45c50f73bfdfb347daac971df06fb. Same BIOS i440fx/KVM single-vCPU 1024 MiB, read-only CD, writable per-guest FAT12 floppy, no NIC or hard disk. Boot from CD and at desktop run:

    cmd /k a:\phx3l.exe a:\phx3l.txt

The fixture initializes USER32, resolves the real Win32 APIs and raw win32u NtUserGetThreadState stub (the actual [syscall disassembly](../tests/results/phase3l-win32k-stub.txt)), and applies irreversible policy only within an isolated child. Verify actual call before and after enable, remote query, new thread, unaffected parent, refusal to disable, unaffected NT clock syscall, error paths and normal child termination. Wait for command prompt, stop guest, then extract PHX3L.TXT; no reads from mounted writable floppies.

## Results

- [New native mitigation regression](../tests/results/phase3l-regression.txt): 57/57 pass, zero failures/skips. Raw Win32k dispatch returns 0xc0000022 on both attempts and from a new thread; ordinary clock syscall, isolated child exit and unaffected parent verified. Actual query permission checks, invalid sizes, alignment, inaccessible memory and unsupported policy rejection verified.
- [All 3A–3K reruns](../tests/results/phase3l-earlier-regression.txt): 488/488 pass, combined 545/545; [separate NX diagnostic](../tests/results/phase3l-nx-rerun.txt): 5/5 matches.
- [Kernel section-cache rerun evidence](../tests/results/phase3l-section-cache-evidence.txt): 3K real prefetch cache observations remain intact.
- [Named ordinal comparison](../tests/results/phase3l-export-comparison.txt): kernel32 1295 -> 1297, NTDLL 1828 -> 1830, zero prior named ordinal changes. Two public APIs and two private transport exports.
- [Brave audit](../tests/results/phase3l-brave-import-audit.txt): direct missing normal pair count 3 -> 1, all existing-OS-DLL missing import references (normal + delay) 35 -> 30; 30 unresolved API-set references and 30 missing-module references remain. No browser launch or sandbox readiness shown.
- Original baseline bootcd SHA verification, installed phase1-installed recovery snapshot and exact patch replay passed. All experimental guests stopped, no host bootloader, physical hardware, installed VM, or PhoenixXP64 changes.

## Next gate

One unresolved direct normal Brave pair remains: WerRegisterRuntimeExceptionModule. Investigate a real bounded WER registration/unregistration and dispatch lifecycle, or tackle unresolved API sets, modules and broader runtime blockers. Never fake crash reporting or security mitigation. A direct import match says nothing about browser safety, startup, dynamic imports, or modern hardware support. Continue native x64 isolated tests; no networking or physical installation yet. Preserve 3K ISO/source and the original recovery baseline.
