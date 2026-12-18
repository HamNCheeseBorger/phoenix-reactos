# Phase 3H — AMD64 package identity and classic desktop namespace

Date: 2026-12-17. Status: verified narrow native AMD64 AppModel implementation; no AppX deployment system.

## Checkpoint

- Parent source checkpoint: 4bf1465b36bdae29e937ed4d9abc1ad0bd5c50d5 (3G).
- Local source commit: b43c1069c3fec19988e57fc7cfd58a34e87c9f62; tree: 58933df7a7b399de49bea024141a744523d22cc9; branch: phoenix/phase3h-package-identity.
- [Patch 0009](../patches/0009-amd64-package-identity.patch): 4 source files, 448 insertions. It is appended to the existing eight numbered patches.
- Candidate ISO (local only): lab/api-live-4LhegmlE/phoenix-api-live.iso (753926144 bytes); SHA-256 d8b64a94abdc652912ffdc8be6122101723f989a9ec43a5ed39f7f1a224e7947.
- Pinned base and patch replay: [all nine patches exactly reconstruct the source tree](../tests/results/phase3h-patch-replay.txt). Local commit IDs are distinct from this harness repository's IDs.
- Original bootcd checksum and phase1-installed snapshot verified. Isolated guests only; no host hardware, networking, PCI passthrough, or original guest disk modified.

## Reason for scope

The 3G handoff proposed prefetch and package identity. Source inspection found MmPrefetchPages in ntoskrnl/mm/ARM3/mdlsup.c returns STATUS_NOT_IMPLEMENTED. The public prefetch API calls for an advisory cache population path (not merely reading each address into the process working set). No honest complete backing implementation exists yet. PrefetchVirtualMemory remains unexported rather than being satisfied with a fake success or regular synchronous page reads.

The AppModel package routines present in the upstream imported Wine implementation are excluded from the ReactOS kernelbase export table. Existing implementations elsewhere contain stubs or partial parsing. The target OS has no AppX/MSIX deployment service, authenticated publisher identity, or process package graph. Native classic desktop applications can nonetheless accurately query an empty deployment namespace and use syntax-only identity conversion. The latter performs meaningful positive work independent of installation.

## Implementation and invariants

| Source file | Change |
|---|---|
| dll/win32/kernel32/client/appmodel.c | New implementation of identity grammar and eight APIs. Source is gated to native AMD64. |
| dll/win32/kernel32/CMakeLists.txt | Build the new translation unit. |
| dll/win32/kernel32/kernel32.spec | Append the eight exports; preserve existing ordinal assignments. |
| sdk/include/psdk/appmodel.h | Public declarations and required size/flag constants. |

Positive syntax-only APIs: PackageIdFromFullName (PACKAGE_INFORMATION_BASIC), PackageFamilyNameFromFullName, PackageNameAndPublisherIdFromFamilyName. Capture the input once into a bounded private array. Validate exactly five full-name fields; name and resource limits and ASCII grammar, case-insensitive reserved names/prefixes, four 16-bit decimal version components, supported architecture tokens, fixed-length base32 publisher ID with forbidden characters disallowed. Support empty resource and bundle "~" syntax. The architecture token x86a64 parses to 14; parsing foreign architectures does not indicate ability to execute them. Preserve input text case; compare syntax tokens ordinal case-insensitively. Validate before writing results. Length units differ: PACKAGE_ID uses bytes; string APIs use characters including NUL. The returned PACKAGE_ID strings reside entirely in the supplied buffer, publisher is NULL for basic identity and reserved field is zero. Exact-size/insufficient-buffer and bounded protected capture/copy are implemented. Null arguments or structurally invalid syntax fail; inaccessible input/output results in ERROR_NOACCESS in tested cases. Unsupported flag combinations rejected. No claim of exact Windows error precedence for all pathological pointer combinations or overlapping independent output buffers.

Installed/package-process queries: GetPackagesByPackageFamily, GetPackagePathByFullName, GetCurrentPackageFullName, GetCurrentPackageFamilyName, GetCurrentPackagePath. Validate syntax and required pointers before returning empty enumeration (zero results), ERROR_NOT_FOUND for a valid but undeployed full name, or APPMODEL_ERROR_NO_PACKAGE for the current classic process. PACKAGE_INFORMATION_FULL returns not found for a syntactically valid package, never synthesizing a certificate/publisher or deployment identity. No AppX package can be installed on the system through these APIs; no fake registration, security token, sandbox, or privileges are provided. If deployment/package process identity is implemented later, replace these empty namespace paths with a genuine per-user catalog and process token/graph lookup. Do not treat parsing as trust.

The existing version-gated GetCurrentPackageId and other remote process package APIs remain outside this phase; do not expose unverified stubs. No kernel code was changed during 3H. The code is original based on public identity syntax, not copied Windows code.

Public API contract references: [identity overview](https://learn.microsoft.com/windows/apps/desktop/modernize/package-identity-overview), [identity sizes](https://learn.microsoft.com/windows/desktop/appxpkg/identity-constants), [flags](https://learn.microsoft.com/windows/win32/appxpkg/package-constants), [PackageIdFromFullName](https://learn.microsoft.com/windows/win32/api/appmodel/nf-appmodel-packageidfromfullname), [PackageFamilyNameFromFullName](https://learn.microsoft.com/windows/win32/api/appmodel/nf-appmodel-packagefamilynamefromfullname), [PackageNameAndPublisherIdFromFamilyName](https://learn.microsoft.com/windows/win32/api/appmodel/nf-appmodel-packagenameandpublisheridfromfamilyname), [GetPackagesByPackageFamily](https://learn.microsoft.com/windows/win32/api/appmodel/nf-appmodel-getpackagesbypackagefamily), [unpackaged process result](https://learn.microsoft.com/windows/msix/detect-package-identity). Microsoft WindowsAppSDK also tests GetPackagePathByFullName for ERROR_NOT_FOUND in its deployment manager code. Windows reference runtime parity has not been tested; strict parser policy and numeric results are verified in this guest.

## Build and test

Same project-local Ubuntu 24.04 GCC/MinGW-w64 13 toolchain, CMake/Ninja, AMD64 Debug, DLL_EXPORT_VERSION=0x600 (not an NT6 kernel). From the reconstructed checkout, preserve baseline artifacts before building.

```bash
source env.sh
cmake --build build-amd64 --target kernel32 --parallel 6
bash tests/build-api-live.sh
bash tests/fixtures/phase3h/build.sh
bash tools/verify-patch-replay.sh 58933df7a7b399de49bea024141a744523d22cc9
```

The initial test build warned about a MinGW UINT32/DWORD pointer type for VirtualProtect; corrected the test declaration and rebuilt before guest testing. No runtime test failures in the final suite. The source was compiled and linked, not merely parsed.

VM: QEMU 8.2/KVM, pc-i440fx-8.2, CPU host, one visible CPU, 2048 MiB, BIOS, VGA std, no NIC or hard disk, read-only LiveCD, primary FAT12 floppy at boot, isolated processes with serial logs and QMP. Use the [test guide](../tests/README.md). Start a guest with the generated test image, complete the LiveCD language wizard, open Run and type cmd /k a:\phx3h.exe a:\phx3h.txt. Wait for COMPLETE then eject before copying report. Separate boots for 3A–3E, 3F, 3G plus NX diagnostic, and 3H. Never hot-swap CD or read/write a mounted writable floppy from the host.

## Evidence

| Suite | Pass | Fail | Skip |
|---|---:|---:|---:|
| 3A | 24 | 0 | 0 |
| 3B | 26 | 0 | 0 |
| 3C | 38 | 0 | 0 |
| 3D | 15 | 0 | 0 |
| 3E | 40 | 0 | 0 |
| 3F | 53 | 0 | 0 |
| 3G | 68 | 0 | 0 |
| 3H | 89 | 0 | 0 |
| Total | 353 | 0 | 0 |

[89 new tests](../tests/results/phase3h-regression.txt): actual parsing, size and buffer canaries, invalid fields, architecture and version bounds, output aliases, empty deployment results, classic process queries, inaccessible buffers and max-length page-boundary input. [264 earlier checks](../tests/results/phase3h-earlier-regression.txt), including the [legacy page priority allocation trace](../tests/results/phase3h-allocation-trace.txt). [Separate NX diagnostic](../tests/results/phase3h-nx-rerun.txt): five matching child-process outcomes, not counted in 353. No failures/skips among the targeted tests. One-vCPU test scope only; not general OS conformance or proof of refined security.

[Export comparison](../tests/results/phase3h-export-comparison.txt): kernel32 named exports 1283 -> 1291; existing names with changed/missing ordinal: zero. [Brave audit](../tests/results/phase3h-brave-import-audit.txt) on same three pinned binaries: unresolved direct normal references 14 -> 12 (unique DLL/function pairs 10 -> 8, baseline 33). Normal plus delay unresolved references to present DLLs 43 -> 41. API-set unresolved references unchanged 30; missing-module references unchanged 30. Static import inventory only; no Brave execution and no guarantee that runtime/package APIs support Chromium's expectations, and dynamic imports remain outside this metric.

## Forward work and rollback

The eight remaining direct normal pairs are GetProcessMitigationPolicy, SetProcessMitigationPolicy, PrefetchVirtualMemory, PowerClearRequest, PowerCreateRequest, PowerSetRequest, GetAddrInfoExCancel, WerRegisterRuntimeExceptionModule. Some refer to security-critical behavior. An audit also shows GetAddrInfoExA/W currently exported as stubs and the legacy NtSetThreadExecutionState does not support normal display/system required flags. Thus adding the cancellation or power exports alone would not deliver useful behavior.

Proposed 3I: audit a genuine asynchronous resolver lifecycle with cancellable requests and offline numeric/loopback tests (no guest network; explicit authorization before network use). Alternatively prioritize a dedicated prefetch cache path or targeted kernel/driver gate if required; do not promise unverified functionality. Retain the independent SMP, NVMe, xHCI, real GPU and physical Dell hardware work queues. Keep app mitigation APIs unexported until their enforced policies are validated, as established in 3G.

Rollback: reconstruct patches 0001–0008 (tree 31fbea52f92f26544392fd30e92af2a8a5588969) or use the prior source branch/candidate. No resetting dirty source or changing the user's preserved baseline/snapshot.
