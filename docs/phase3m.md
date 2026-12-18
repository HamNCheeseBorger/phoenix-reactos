# Phase 3M — bounded native AMD64 runtime exception callbacks

## Objective and provenance

Implement genuine registration and unregistration, not a success stub, for the final direct unresolved normal-import pair in the pinned three-image Brave audit. The public contract is informed by Microsoft Learn's [register](https://learn.microsoft.com/en-us/windows/win32/api/werapi/nf-werapi-werregisterruntimeexceptionmodule), [unregister](https://learn.microsoft.com/en-us/windows/win32/api/werapi/nf-werapi-werunregisterruntimeexceptionmodule), [exception information](https://learn.microsoft.com/en-us/windows/win32/api/werapi/ns-werapi-wer_runtime_exception_information), [event](https://learn.microsoft.com/en-us/windows/win32/api/werapi/nc-werapi-pfn_wer_runtime_exception_event), [signature](https://learn.microsoft.com/en-us/windows/win32/api/werapi/nc-werapi-pfn_wer_runtime_exception_event_signature) and [debugger callback](https://learn.microsoft.com/en-us/windows/win32/api/werapi/nc-werapi-pfn_wer_runtime_exception_debugger_launch) documentation. Independent implementation, no proprietary source or Windows binaries.

- Parent source: 0ed04a46266a8378cdcadd221a0a576d911a6c98 (3L).
- AMD64 NT6 export table only; adds kernel32 register/unregister, a private transport header, and native phxwer.exe. No kernel syscalls, no WER service, no new privileged process.
- Public function signatures match the native pointer ABI; documented callback layout has historical prefix plus fatal/reserved fields. Project-specific limits and failure status codes are not full Windows parity.

## Design

A process-local 16-slot table holds copied MAX_PATH local canonical DOS DLL paths and opaque ULONG_PTR contexts. Identical case-insensitive path/context pairs register idempotently; distinct contexts are distinct entries. Invalid pointers, malformed paths, unallowlisted DLLs, wrong registry types, missing files, exhausted slots and unknown unregister pairs fail. Uses machine-wide RuntimeExceptionHelperModules DWORD values named by exact paths; contents are ignored. Unregister also works after registry revocation. No module load occurs during registration. Nonblocking interlocked lock protects array updates/snapshots, so abandoned locks do not block a crash. Busy returns a Win32 HRESULT. Unknown pair returns HRESULT_FROM_WIN32(ERROR_NOT_FOUND), not the documented custom WER_E_NOT_FOUND; no claim of exact error-code parity. The table is process lifetime state, not persistent.

Existing UnhandledExceptionFilter paths retain debugger and application top-level filter precedence. When the existing filter declines, one guarded local report may use a same-token child with no inherited handles; CSRSS, impersonating threads and a process with the Phase 3L Win32k restriction are excluded. Snapshot includes a copied exception record (remote linked-record pointer cleared), CPU context, and fixed-size registrations. Anonymous mapping, explicit system32 helper image, minimal empty environment, system directory CWD, actual parent PID check and narrowly scoped duplicated process/thread handles. The helper first drops its parent duplication handle and mapping before loading allowlisted DLLs. Rechecks HKLM allowlist immediately before load, only absolute local paths with DLL-load-directory and system32 dependency flags, no current-directory fallback. Trust administrator-curated paths and their ACLs; this same-token transport is not a security boundary against the process owner. No elevation, no automatic debugger launch, no upload, no report archive. Callback output is transient, not submitted or saved by the OS. Callback fixture writes a synthetic trace for validation.

Calls event, bounded 1–10 signatures, then debugger callback in registration order until a claimant completes. Missing required exports, rejected claims and malformed outputs are ignored. The debugger request is never executed. Parent waits at most eight seconds *after successful process creation*, terminates owned helper on timeout, and preserves existing exception handling/disposition. Local callbacks run despite SEM_NOGPFAULTERRORBOX (which suppresses UI); this is a deliberate local-only deviation, not Windows policy equivalence. No global WER policy engine, fail-fast/stack-overflow/kernel crash path, arbitrary Windows WER return-code parity, protected-process or broader sandbox support, full heap/loader-corruption resilience, network or SMP/race stress. Callback DLL is trusted same-token code, not sandboxed. Child creation itself has no hard deadline. No claim of full Windows Error Reporting.

## Startup exception fix

Two preliminary images/fixtures returned a child process exit status of 0x80 instead of the requested exception, and no callback trace. A CRT-free child reproduced this behavior. Disassembly of the original AMD64 BaseProcessStartup showed no emitted exception handler: the noreturn ExitThread call inside the PSEH try let GCC eliminate the handler. The process and thread startup wrappers now leave the protected region normally and perform the exit outside it; exception code is stored in a volatile stack slot by the filter, not in a register that the filter trampoline restores. The same existing UnhandledExceptionFilter decides disposition. No policy downgrade. The new disassembly confirms both filter and handler emission. Preliminary 29 passed / 4 failed checks are not counted as verified successes of the final candidate, and are retained separately.

## Reproduction

- Source commit 954869f2ac60370e31d28041717a3ac5d3756c79; tree 0a41a8532e22533a98079cf6f439ed032e2bff4a; branch phoenix/phase3m-runtime-wer.
- [Patch 0014](../patches/0014-amd64-wer-runtime-exception.patch); [exact fourteen-patch replay](../tests/results/phase3m-patch-replay.txt).
- Build: Linux Mint project-local MinGW GCC 13-posix; QEMU 8.2.2.
- Final native AMD64 LiveCD: lab/api-live-puaiqoR9/phoenix-api-live.iso, SHA-256 5862ad59bd0eda4d056499eaf2436f1d08dd35cae7028038f0de36873f3d6f0d.
- Explicitly rebuild both changed targets before staging a uniquely named ISO; the ISO script itself rebuilds only kernel32.
- Changed startup wrappers are shared source; only native AMD64 was tested, not x86/ARM.

```bash
source env.sh
cmake --build build-amd64 --target kernel32 phxwer --parallel 6
bash tests/fixtures/phase3m/build.sh
bash tests/build-api-live.sh
bash tools/verify-patch-replay.sh 0a41a8532e22533a98079cf6f439ed032e2bff4a
```

Boot isolated KVM i440fx BIOS, one vCPU, 1024 MiB, -nic none, read-only CD, no hard disk, fresh writable FAT12 fixture floppy as A: at startup. After desktop run:

```text
cmd /k a:\phx3m.exe a:\phx3m.txt
```

Synthetic child process has no CRT and intentionally raises an application exception; the fixture temporarily writes and deletes only its allowlist value in the disposable guest registry. Never run on the installed recovery VM or a physical computer. Wait for command prompt, stop guest, extract PHX3M.TXT from unmounted floppy. The DLL writes test markers, not real crash data; reports and serial evidence contain no user files. Do not read/write mounted floppy from the host.

## Measured results

- [Final native WER regression](../tests/results/phase3m-regression.txt): 42/42 pass, zero failures. Earlier 33/33 first corrected run archived [separately](../tests/results/phase3m-initial-success.txt); not counted twice. The child exits with original e1234567; separate-process callbacks validate target process/thread IDs, original exception and CPU context, claim order and signatures. [Aggregate helper exits](../tests/results/phase3m-dispatch-evidence.txt).
- [3A–3L reruns](../tests/results/phase3m-earlier-regression.txt): 545/545, combined 587/587; [NX diagnostic](../tests/results/phase3m-nx-rerun.txt): 5/5. Section-cache rerun [evidence](../tests/results/phase3m-section-cache-evidence.txt).
- [Named ordinal comparison](../tests/results/phase3m-export-comparison.txt): kernel32 named exports 1297 -> 1299 with no prior changes; NTDLL 1830 -> 1830.
- [Brave static audit](../tests/results/phase3m-brave-import-audit.txt): final direct missing normal OS DLL/function pair 1 -> 0 (33 originally), OS missing normal+delay import references 30 -> 29; API-set unresolved references 30 and missing-module references 30 remain. Export inventory is not application launch, function parity or sandbox readiness.
- [Preliminary CRT child](../tests/results/phase3m-preliminary-crt.txt) and [CRT-free child](../tests/results/phase3m-preliminary-native.txt) both showed the same four failing cases; fixed source rather than reducing expected behavior. Neither is counted toward final results. The corrected startup handler machine code is archived in [startup evidence](../tests/results/phase3m-startup-evidence.txt).
- Original baseline SHA verified, installed phase1-installed snapshot remains intact and qemu-img check passed. Experimental guests stopped, no physical hardware, disk, bootloader, network or PhoenixXP64 changes.

## Next gate (Phase 3N proposal)

Audit the thirty unresolved API-set references and the thirty missing-module references against the real loader/API contracts; distinguish unique pairs and forwarder/API-set mappings, implement a small genuine behavior subset with executable guest fixtures. Continue runtime prerequisites, eventually controlled offline browser startup only when appropriate. No fake APIs, disabling sandbox or physical deployment.
