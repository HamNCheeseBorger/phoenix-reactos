# Phase 3N — native AMD64 API-set aliases and process-local address waits

Date: 2026-12-18. Parent: verified 3M source 954869f2ac60370e31d28041717a3ac5d3756c79, tree 0a41a8532e22533a98079cf6f439ed032e2bff4a. Phase 3N source commit 9f704edaa10456a3de96f725c7661fe7e34828fa, tree 115b77e4261e94eef69d1faaab1f0c6f66bd704c, branch phoenix/phase3n-apiset-wait. [Patch 0015](../patches/0015-amd64-apiset-wait.patch); [exact fifteen-patch replay](../tests/results/phase3n-patch-replay.txt).

## Why this phase

Brave's pinned native AMD64 images have no missing direct normal OS export pairs remaining, but their delay imports and transitive dependencies matter. The previous import inventory deliberately labeled every API-set reference unresolved rather than assuming that a name or a generated schema entry grants real behavior. This phase closes a narrowly scoped subset with real loader routing and address synchronization, not compatibility stubs.

| Exact bare contract (optional .dll, case-insensitive) | Actual System32 host | Pinned Brave references |
|---|---|---:|
| api-ms-win-core-synch-l1-2-0 | kernel32.dll | 6 |
| api-ms-win-core-winrt-string-l1-1-0 | combase.dll | 4 |
| api-ms-win-core-winrt-l1-1-0 | combase.dll | 8 |

## Design

- Preserve the existing ReactOS API-set table and version-sensitive fallback. A small AMD64-only exact-name X-macro list in sdk/lib/apisets/phoenix_apisets.inc takes precedence for these three aliases, independent of manifest version. Counted Unicode prefix/suffix comparisons replace the potentially unaligned prefix read and avoid reading outside a counted suffix; the resolved flag resets even on a version miss. No wildcard, version guessing, blanket unknown-contract blocking or full path redirection. Existing loader builds the full trusted System32 host path; guard result length and propagate unrecoverable redirection errors in LdrLoadDll. SxS behavior otherwise remains upstream.
- Implement native RtlWaitOnAddress and RtlWakeAddressSingle/All in the AMD64 RTL with a fixed 256-slot process-local queue, one auto-reset kernel event per registered waiter, and one SRW lock for comparison, insertion, signaling and cleanup. Valid comparisons are 1, 2, 4 or 8 bytes; mismatch returns immediately, equal zero timeout returns STATUS_TIMEOUT, finite/infinite/absolute native timeout delegated to NtWaitForSingleObject. Captured timeout and memory comparison have SEH protection. Native errors are translated by the Win32 wrappers; success preserves last error. Wake uses matching pointer identity, FIFO list, no credit to future waits; it does not read the memory at that address. Timeout/wake race: once a wake wins slot removal, return success; otherwise waiting status is retained.
- Existing active ntdll_vista.dll bridge must forward the three AMD64 exports to ntdll.dll where the **one shared** process-local queue lives. Kernel32's import of the bridge in this export-version configuration exposed old stub implementations in the initial test. Merely rebuilding the shim would duplicate the queue, so forward to the native DLL rather than create two unrelated implementations.
- HSTRING and RoInitialize/RoUninitialize use existing ReactOS combase code; no new WinRT subsystem. Registry-backed activation uses existing implementation, with only nonexistent-class failure verified. Do not claim full activation, app packages, Windows Runtime parity or support for every export of a contract.

## Verified runtime evidence

[65-check guest report](../tests/results/phase3n-regression.txt). Synthetic fixtures use dynamic alias loading, case-insensitive suffixless names, host identity, current-directory poison contract and host copies, nonexistent exact-name and export behavior, real static imports to three aliases, PE forwarded exports, release with a second alias reference, exact 1/2/4/8-byte comparisons, invalid input/error paths, real finite timeout, no wake credit, isolated addresses, native single wake to Win32 waiting threads, exact one/all wake behavior, 20 repeated finite-timeout cleanup cycles, native timeout status and shim/native function identity. HSTRING tests cover copy semantics with embedded NUL, canonical empty value, reference semantics and errors. COM apartment tests cover STA initialization/reference balance, mode-change rejection, teardown followed by MTA, and negative activation.

First guest [36 pass / 26 fail](../tests/results/phase3n-preliminary-regression.txt): when kernel32 imported ntdll_vista.dll, despite direct NTDLL tests passing, the real Win32 API still called the old wait stub. Corrected by forwarding the AMD64 shim, rebuilt **all three** touched DLLs, and added three checks (shim identity and repeated timeout cleanup). Final result 65/65. This failure is retained rather than erased.

[Export comparison](../tests/results/phase3n-export-comparison.txt): kernel32 1299 -> 1302, ntdll 1830 -> 1833, ntdll_vista 81 -> 81; zero prior named ordinal changes. [Brave static audit](../tests/results/phase3n-brave-import-audit.txt): 18 mapped API-set references, zero missing exports in these mapped hosts, 12 unresolved API-set references (30 originally), 29 missing OS export references, 30 missing-module references. No actual Brave execution. The optional audit switch reads the exact source include, resolves only native AMD64 hosts in the graft manifest, checks host machine and actual named/ordinal export presence; old default remains conservative.

The exact final ISO also passed [all 587 prior Phase 3A–3M checks](../tests/results/phase3n-earlier-regression.txt), for **652/652 targeted checks** total, plus [five separate NX diagnostics](../tests/results/phase3n-nx-rerun.txt). [Focused loader evidence](../tests/results/phase3n-loader-evidence.txt) includes actual alias redirection and corrected shim forwarders. [Preservation evidence](../tests/results/phase3n-preservation.txt) records original baseline checksum, installed snapshot, clean image inspection and stopped disposable guests.

## Reproduction

Linux Mint host; project-local MinGW GCC 13-posix; QEMU 8.2.2. Native AMD64 Debug, DLL_EXPORT_VERSION=0x600, one vCPU BIOS i440fx, RAM 1024 MiB, -nic none, readonly LiveCD, no hard disk, disposable FAT12 fixture floppy attached at boot. Corrected LiveCD: lab/api-live-VIxhSo6M/phoenix-api-live.iso, SHA-256 99c3e93922bd6837e6d0a87f4b8b1180305a4f164ede25ec51102ba4a1ec6b56. Candidate is local only; do not redistribute the ISO.

~~~bash
source env.sh
cmake --build build-amd64 --target ntdll ntdll_vista kernel32 --parallel 6
bash tests/fixtures/phase3n/build.sh
bash tests/build-api-live.sh
bash tools/verify-patch-replay.sh 115b77e4261e94eef69d1faaab1f0c6f66bd704c
~~~

Use the newly created regression floppy path. Boot an isolated guest and run:

~~~text
cmd /k a:\phx3n.exe a:\phx3n.txt
~~~

After the prompt returns, stop the guest first; extract guest-written PHX3N.TXT with mtype. To reproduce the reference app static inventory from build-amd64/boot, use tools/pe-import-audit.py with --graft-list bootcd.Debug.lst, --app-dir pointing to the local verified Brave extraction, --phoenix-apisets pointing to source/sdk/lib/apisets/phoenix_apisets.inc and the same three images. This is an export inventory, not a complete dynamically resolved API or forwarded-export analysis.

## Limits and remaining work

- The wait queue is bounded to 256 concurrent pending calls; exhaustion returns failure, not false success. It uses one process-local global lock and one kernel event per pending wait, not the Windows implementation or an optimized futex/keyed-event fast path. Bytewise comparison can observe changing bytes under concurrent writes; callers must recheck their value after wake. No SMP, cross-process shared-memory wake, alignment/atomic-snapshot guarantee, saturated 256-slot or forced-termination/abandoned-lock regression. Forced termination can leave a slot or lock stranded until process exit; do not claim resilience. Absolute timeout and infinite waits exist in implementation but were not independently stress-tested.
- Tested only exact native AMD64 Debug configuration (0x600 export version); no x86, ARM, alternate export-version, or clean-host build verification. CWD poisoning is a focused synthetic test, not proof of a security boundary against every DLL search or injection attack. No full Windows API-set namespace/schema, manifest policy parity, caller-specific or all-version mappings.
- No hardware, physical power, real networking, graphics, Media Foundation or browser sandbox guarantees. Missing references include realtime clocks, handle comparison, DPI scaling, power API sets, Media Foundation, DirectComposition and D3D12. Proposed 3O: genuine bounded realtime/handle/power API-set prerequisites after audit; do not fake access checks, object identity or power data. Roll back by selecting the 3M source checkpoint/tree and preserved 3M candidate ISO, not by modifying the installed recovery guest.

