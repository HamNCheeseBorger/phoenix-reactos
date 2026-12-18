# Phase 3I — Native AMD64 extended Winsock resolver lifecycle

Date: 2026-12-17. Parent: `b43c1069c3fec19988e57fc7cfd58a34e87c9f62` (Phase 3H).
Source checkpoint: `c43b9aad5b32d4c6c86127d4e2ad97bba13e0f19`, branch `phoenix/phase3i-resolver-lifecycle`, tree `635d37d404d915b27a4ae728e715070a88588286`.
Patch: [0010](../patches/0010-amd64-resolver-lifecycle.patch).

## Objective

Implement working extended address resolution and caller-visible cancellation instead of adding an isolated success stub for the next missing mandatory Brave import, `GetAddrInfoExCancel`. Preserve the existing AMD64 ABI and legacy Winsock callers. This is an offline compatibility milestone, not a modern DNS stack or a browser launch.

## Implementation map

- `dll/win32/ws2_32/src/addrinfoex.c`: captures input into bounded private storage; constructs real IPv4/IPv6 numeric and localhost/wildcard socket address lists, TCP/UDP service selection and canonical-name allocation. A synchronous ANSI wrapper converts the returned canonical strings to ANSI; both free paths release actual allocations. The legacy ANSI export is named `FreeAddrInfoEx` (SDK aliases FreeAddrInfoExA).
- Wide synchronous and asynchronous calls share the resolver. Ordinary ASCII IPv4 hostnames use the existing namespace provider machinery, with NS_ALL or NS_DNS. `getxbyxx.c` passes the namespace into the existing lookup and preserves default legacy behavior for existing callers. Scope and provider limitations are explicit.
- A lock-protected list tracks monotonically allocated, opaque request tokens; each accepted operation has copied inputs, a gated worker and optional deadline timer, bounded total outstanding work (64), private completion event, loader references and Winsock startup reference. Event handles are duplicated. No asynchronous impersonating caller is accepted because the worker must not silently drop its security context.
- Cancellation, timeout and completion compete for one terminal publication. The winner removes the live token, writes the result/status and signals the event or invokes the callback outside the lock. A losing worker frees its private result without touching caller buffers. Cancellation does **not** guarantee interruption or abortion of an already blocking legacy provider. The caller must keep OVERLAPPED, output storage and callback executable until the terminal event/callback. No IOCP integration is claimed.
- `ws2_32.spec` switches four existing stubs to real AMD64 implementations at the same named ordinals (other architectures stay on original path), adds cancel and result exports. CMake and the SDK header provide build/prototypes. The implementation uses Vista-era declarations locally, not a global OS target version change.

## Build / reproduction

From the harness root, with the exact prior tree and project-local MinGW GCC 13 toolchain:

```bash
source env.sh
cmake --build build-amd64 --target ws2_32 --parallel 6
bash tests/build-api-live.sh
bash tests/fixtures/phase3i/build.sh
bash tools/verify-patch-replay.sh 635d37d404d915b27a4ae728e715070a88588286
```

The LiveCD was incrementally staged from existing grafts after building ws2_32 explicitly. Candidate local path: `lab/api-live-HVZTqKYq/phoenix-api-live.iso`, SHA-256 `03ee36a1f445bdcd3c225652b3933f55f6a523c9cb65293206fca208692757a0`.
No hard disk, no NIC, BIOS i440fx/KVM, host CPU, one virtual CPU, 1024 MiB RAM, VGA std, read-only CD and one cloned writable floppy. This uses less guest RAM than 3H to limit host resource pressure. No installed baseline, host disks or other OS images modified.

Guest command:

```text
cmd /k a:\phx3i.exe a:\phx3i.txt
```

The test uses native PE32+ MinGW and dynamically resolves each new/converted symbol; link only existing Winsock functions and legacy dependencies. Wait for completion, eject/quit and extract from the unmounted floppy.

## Results

- [Phase 3I guest report](../tests/results/phase3i-regression.txt): 40/40 new, all six callable exports; real sockaddr/port/canonical data checked; startup and negative cases; event and callback paths; finite/zero synchronous and async deadlines; two independent submissions with captured input; 32/32 cancellation-wins races; stale tokens and no late write after notification.
- [Prior suites rerun](../tests/results/phase3i-earlier-regression.txt): 353/353, A–H; combined 393/393 targeted behavior checks. [NX rerun](../tests/results/phase3i-nx-rerun.txt): 5/5 independent diagnostic matches.
- [Export comparison](../tests/results/phase3i-export-comparison.txt): 182 -> 184 named exports, all prior ordinals preserved. Cancel=182, result=183. Four prior named exports remain at ordinals 25, 26, 28, 29. The original file was a stub for those four.
- [Same Brave input audit](../tests/results/phase3i-brave-import-audit.txt): distinct normal direct missing OS DLL/function pairs 8 -> 7, corresponding refs 12 -> 11, all present-OS-DLL normal+delay missing refs 41 -> 40. API-set unresolved 30 and missing module 30 reference entries remain. Export inventory does not prove runtime compatibility.
- [Patch replay](../tests/results/phase3i-patch-replay.txt) matches exact source tree with all ten ordered patches. Original baseline bootcd SHA-256 verification passed; phase1-installed snapshot still exists. Disposable guests stopped after extracting results.

### Initial failures and fixes

First compile failed because the ReactOS NT5.2 SDK target gated ADDRINFOEX types, and compact SEH statements caused compiler pragma errors. Selected NT6 declarations only in the new translation unit and expanded SEH syntax; subsequent DLL build linked and the candidate booted. Initial probe reported one failed export lookup: the test requested FreeAddrInfoExA rather than the actual ANSI symbol FreeAddrInfoEx. Corrected the fixture (not the OS binary), retested exactly the same ISO and passed all 40 checks. The first report and build logs are retained locally.

## Boundaries and next gate

The offline numeric/localhost/wildcard, event/callback and timer/cancellation lifecycle are tested. No real external DNS traffic, DNS provider completion while genuinely blocked, named service runtime validation, IPv6 hostname DNS, IDN, scopes, per-provider GUID, combined provider results, advanced flags (including ADDRCONFIG), full Windows WSACleanup interruption parity, IOCP, ANSI asynchronous behavior, multi-core stress or non-AMD64 implementation is verified. A cancelled lookup may occupy one of the 64 slots while the underlying provider finishes. The inherited namespace provider's behavior remains subject to its upstream limitations. Do not expose this experimental OS to the public internet or assume a secure browser sandbox.

Next suggested **3J**: investigate real power-request object/counter lifecycle via the NT power manager. Only add PowerCreateRequest, PowerSetRequest and PowerClearRequest if their observable request semantics and final-release behavior can be implemented and tested; if the kernel subsystem cannot support them, document and defer. Remaining direct pairs also include prefetch, process mitigation queries/enforcement and WER. Keep graphics, driver, SMP, physical deployment and security gates distinct.
