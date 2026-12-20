# Phoenix ReactOS developer handoff

Start here if you are a human contributor or a coding agent joining the project with no prior conversation.

## Verified checkpoint (Phase 3S, 2026-12-19)

This repository is the **development harness and patch series**, not a full ReactOS source fork. The separate upstream checkout is reconstructed from the pinned base below. Do not confuse commits in this GitHub repository with commits in that source checkout.

- Base upstream: [ReactOS f931465ce595b06cf24fc3134450cabfffc6bfc9](https://github.com/reactos/reactos/commit/f931465ce595b06cf24fc3134450cabfffc6bfc9).
- The source checkout is at `9cfd4e7c5e061b4d7f325087e3b9a1fa311b6d21` on `phoenix/phase3s-user-power`. Reconstruct tree `01b06b217415d4a7148166167f19f6d786f297a5` with the ordered patches. Commit IDs may differ on replay.
- Architecture: native AMD64 Debug, NT6 export table `DLL_EXPORT_VERSION=0x600` (not an NT6 kernel).
- Tested environment: isolated QEMU/KVM, BIOS i440fx, 1 visible CPU, 1 GiB RAM. No networking or hard disk during Phase 3S.
- All 1,039 targeted Phase 3 checks passed. See [54 new](../tests/results/phase3s-regression.txt), [985 earlier](../tests/results/phase3s-earlier-regression.txt), [36 separate host tests](../tests/results/phase3s-parser.txt) and [five NX matches](../tests/results/phase3s-nx-rerun.txt).
- Candidate SHA-256: `315638ab55c3df8e28e97b8f233639abfa3c55f972b56ee059e6bb3e294b0058`. ISO is local only and not included in Git.
- Prior installed recovery snapshot and baseline ISO were preserved.

## Reading order

1. [AGENTS.md](../AGENTS.md): project operating rules, safety boundaries, definition of done.
2. [README.md](../README.md): goal, architecture and scope.
3. [WORKSPACE.md](../WORKSPACE.md): chronological record.
4. [Phase 3S](phase3s.md) and its linked tests, then specific older phase notes if changing their code.
5. [Brave audit](brave-x64.md), [Phase 3S audit](../tests/results/phase3s-brave-import-audit.txt), and [hardware plan](hardware-dell-precision-7730.md).

## Patch sequence (apply only to a clean upstream source checkout)

| Order | Patch | Phase |
|---:|---|---|
| 1 | [0001](../patches/0001-processor-thread-architecture-apis.patch) | 2B: processor/thread architecture |
| 2 | [0002](../patches/0002-psapi-stack-srw-locale.patch) | 3A: PSAPI, stack, SRW and locale |
| 3 | [0003](../patches/0003-firmware-processor-topology.patch) | 3B: firmware and topology |
| 4 | [0004](../patches/0004-registry-openex-working-set.patch) | 3C: registry / working set |
| 5 | [0005](../patches/0005-amd64-precise-clock.patch) | 3D: precise system time |
| 6 | [0006](../patches/0006-amd64-discard-virtual-memory.patch) | 3E: real backing-page reclamation |
| 7 | [0007](../patches/0007-amd64-dll-search-policy.patch) | 3F: restricted loader search policy |
| 8 | [0008](../patches/0008-amd64-page-priority.patch) | 3G: native page priorities and machine information |
| 9 | [0009](../patches/0009-amd64-package-identity.patch) | 3H: native package identity grammar and classic desktop queries |
| 10 | [0010](../patches/0010-amd64-resolver-lifecycle.patch) | 3I: extended Winsock resolver and cancellation |
| 11 | [0011](../patches/0011-amd64-power-request.patch) | 3J: kernel-owned power request object lifecycle |
| 12 | [0012](../patches/0012-amd64-section-prefetch.patch) | 3K: native mapped-data section-cache prefetch |
| 13 | [0013](../patches/0013-amd64-process-mitigation.patch) | 3L: actual AMD64 DEP and Win32k dispatch policy |
| 14 | [0014](../patches/0014-amd64-wer-runtime-exception.patch) | 3M: runtime exception module lifecycle and native startup handler |
| 15 | [0015](../patches/0015-amd64-apiset-wait.patch) | 3N: scoped API-set loader mapping and process-local wait/wake |
| 16 | [0016](../patches/0016-amd64-realtime-handles.patch) | 3O: precise interrupt clocks, object identity and two aliases |
| 17 | [0017](../patches/0017-amd64-power-scheme-read.patch) | 3P: real legacy-profile AC/DC scheme reads and power-setting alias |
| 18 | [0018](../patches/0018-amd64-system-dpi.patch) | 3Q: native system DPI and process registration, scaling alias |
| 19 | [0019](../patches/0019-amd64-power-base.patch) | 3R power queries, firmware and battery platform roles, power-base mapping |
| 20 | [0020](../patches/0020-amd64-user-power.patch) | 3S USER32 window notifications and snap state |

### Independent reproduction

Use a **new development directory**, not the existing lab with recovery data. On a compatible Linux Mint/Ubuntu 24.04 AMD64 host with git, C/C++ build tools, QEMU/KVM, mtools and xorriso already available, clone the harness. Run `bash setup.sh` to pin upstream and unpack local toolchain packages. Build the pristine baseline with `bash build.sh`, then preserve its ISO and checksum separately before changing source. The setup script refuses to overwrite a patched source checkout. The exact host package set is recorded in [toolchain-manifest.txt](../toolchain-manifest.txt); a fresh-host end-to-end setup has not been validated.

The following reconstruction sequence has been verified in an isolated Git index against the exact 3S source tree ([replay evidence](../tests/results/phase3s-patch-replay.txt)); a fresh-host end-to-end build remains unverified.

```bash
# From the NEW harness root; run in Bash.
set -euo pipefail
test "$(git -C source rev-parse HEAD)" = f931465ce595b06cf24fc3134450cabfffc6bfc9
test -z "$(git -C source status --porcelain)"
git -C source switch -c phoenix/reconstructed-3s
for patch in "$PWD"/patches/{0001,0002,0003,0004,0005,0006,0007,0008,0009,0010,0011,0012,0013,0014,0015,0016,0017,0018,0019,0020}-*.patch; do
  git -C source apply --check "$patch"
  git -C source apply --index "$patch"
  git -C source diff --cached --check
  git -C source commit -m "Apply $(basename "$patch")"
done
```

Check the ordered patches without altering the current checkout/index with `bash tools/verify-patch-replay.sh 01b06b217415d4a7148166167f19f6d786f297a5`. Configure your own Git identity for these local commits. If any patch fails, stop and inspect the pinned source/patch version; do not skip it, apply with fuzz, or reset an existing developer's checkout.

Build in a separate output directory or preserve the Phase 1 bootcd before rebuilding. Source `env.sh` in each new build shell. Incremental builds should explicitly regenerate the targets touched by the proposed change, including ntoskrnl/ntdll when modifying a syscall. `tests/build-api-live.sh` stages a uniquely named ISO without overwriting bootcd.iso; it only explicitly rebuilds kernel32 and assumes the other grafted files and boot artifacts are current. A patched fresh build should use the regular build pipeline (after preserving the baseline). Record actual commands, toolchain version and ISO checksum.

## Regression and evidence

See [tests/README.md](../tests/README.md) for offline test media. Use a new disposable guest with `-nic none`, no hard drive and all test media safely scoped to the project; never reuse the installed recovery snapshot for destructive tests. Do not hot-swap optical media (known CDFS crash); do not access a writable mounted floppy image from the host until after guest reports finish and the media is ejected or VM stopped. The 3F guest did not recognize a second or hot-swapped floppy; reboot with the desired cloned floppy attached at startup as drive A.

Tests must validate actual observable behavior, error paths, independent instances/handles, and lifecycle. Record failures and skips, not only successes. For export changes, compare prior named ordinals and audit the identical reference application files without executing them. Record guest-written reports and the exact ISO hash against which they ran. A static import match is not a runtime success.

## Current boundaries, work queues and design intent

- **Application compatibility.** The pinned three-file Brave audit fell from 33 missing direct normal DLL/function pairs in existing OS libraries to zero. All 30 API-set references map to existing host exports. There are still 26 missing OS export references and 30 missing-module references. Browser startup and sandbox behavior remain unverified.
- **Phase 3G (verified):** native page priorities are backed by an actual legacy MC_USER page-list ordering policy, with bounded PFN-locked trimming. New allocation ordering (not actual pressure-driven eviction) is demonstrated; ARM3 coverage and SMP remain unverified. Five isolated NX mapping cases behaved as expected; Phase 3L adds a limited enforced policy surface; wider mitigation coverage remains absent.
- **Phase 3H (verified):** native package identity grammar and classic desktop query behavior with eight exports. Valid uninstalled packages are distinct from malformed identities. No AppX/MSIX deployment support, packaged process graph, or security identity is claimed. The driver-facing MmPrefetchPages remains unimplemented; Phase 3K uses the real legacy datafile section cache, not virtual-address reads.
- **Phase 3I (verified):** native extended Winsock resolver lifecycle, bounded async work, event/callback, timeouts, cancel and result exports. Numeric IPv4/IPv6 and local resolution verified offline; legacy IPv4 provider path not validated on real DNS, no guarantee of stopping blocked provider work, no IOCP, advanced flags or IPv6 hostname DNS. See the phase report for caller lifetime and security boundaries.
- **Phase 3J (verified request lifecycle):** native kernel-owned counted display/system requests, bounded captured reasons, access-checked handles and normal final-reference/process-exit cleanup. Genuine aggregate and session execution-state queries, not actual physical power policy. Detailed reasons, away mode, execution-required and Windows native info-class ABI not implemented; secure screensaver/lock behavior unchanged. No physical sleep/monitor-off, SMP or cross-session runtime validation.
- **Phase 3K (verified datafile subset):** native AMD64 bounded mapped-data range prefetch through real section-cache paging I/O, not target virtual reads or working-set pinning. Six cold pages demonstrably loaded, repeat requests reused cached pages, remote PROCESS_VM_READ handle verified. Private ARM3, pagefile/image, partial-VDL, cross-view and Windows native ABI not implemented. Driver MmPrefetchPages remains unimplemented; SMP/race stress and actual app performance unverified.
- **Phase 3L (verified subset):** immutable native AMD64 DEP query and actual one-way per-process Win32k syscall dispatch restriction, query access checks, raw denial before GUI conversion and GDI batch, and independent processes/threads. Public DEP setters return unsupported. No ASLR, dynamic-code, CFG, or other modern security policy claim; no creation attributes or SMP/in-flight stress.
- **Phase 3M (verified subset):** bounded per-process WER register/unregister, machine allowlist, real same-token local callback dispatch, actual AMD64 process/thread startup exception handler fix. No reporting archive, upload, service, custom debugger launch, full WER policy or sandbox. No dispatch for impersonating/restricted processes; arbitrary Windows HRESULT parity not claimed.
- **Phase 3N (verified subset):** three exact AMD64 aliases to System32 kernel32/combase, true bounded per-process wait/wake queue shared across native and Win32 entry points, dynamic/static/forwarded imports and HSTRING and basic apartment behavior. No full WinRT activation or API-set schema, atomic-snapshot guarantee, SMP, alternate export-version, cross-process wake or forced termination resilience. 65 new tests; [preliminary failed run](../tests/results/phase3n-preliminary-regression.txt) documents how the stale shim was fixed.
- **Phase 3O (verified subset):** active-state interrupt/QPC correlation with bounded interpolation; real kernel-object identity via referenced caller-mode handles with no added access, and exact realtime/handle API-set aliases. No sleep/hibernate accounting, full SMP or alternate HAL, transactional handle reuse or legacy console handle identity. 71 new checks, unchanged old named ordinals and syscall prefix; initial build-layout failure recorded.
- **Phase 3P (verified subset):** read actual current-user legacy policy and deterministic private GUID identity; genuine AC/DC display, disk and sleep idle timeouts, buffer negotiation and mapped-page span preflight (no concurrent-unmap guarantee). Existing fake-success modern value writes and active setter now fail explicitly. 96 new tests including two initial inaccessible-pointer failures and correction; no canonical Windows scheme GUIDs, physical power enforcement or full policy API.
- **Phase 3Q (verified subset):** genuine native system/monitor/window logical DPI, scale quantization, one-way process declaration locked by real HWND allocation, caller-mode process handle checks, and exact scaling alias. 86 tests including single-winner 8-thread registration and independent process lifecycle. Only system-native coordinates; no per-monitor/unaware virtualization, raw DPI or manifests. One 96-DPI monitor tested; no SMP or hotplug.
- **Phase 3R (verified subset).** Native ACPI profile and battery fallback, V1 tablet conversion, three read-only power information levels and exact power-base mapping. A restricted token retained its privilege attributes. The guest had no battery and a revision 1 FADT. Synthetic tests cover nonzero firmware roles and battery-present decisions. See [limitations and rollback](phase3r.md#scope-and-rollback).
- **Phase 3S (verified subset).** AMD64 window subscriptions require the optional QEMU provider. Both coordinated and timed runs delivered suspend and automatic resume. Win+Left sets native snap state. No physical sleep or callbacks. See [limitations and rollback](phase3s.md#rollback).
- **Phase 3T (proposed).** Trace real pointer devices, identity and removal before exposing enumeration. See [eight delayed USER32 imports](brave-x64.md#remaining-user32-work).
- **Hardware:** UEFI reached the desktop in a separate Q35/OVMF test; xHCI and NVMe initialization failed, SMP still exposed a single processor. Hardware driver and multicore gates remain separate. Do not perform a physical installation or change host hardware without explicit permission.
- **Scope:** native x64 application compatibility comes first. WOW64, graphics acceleration, modern network support, multi-core stability and physical target enablement are substantial future work.
- **Security/licensing:** use public API documentation, independent implementations and appropriately licensed upstream code. No proprietary Windows binaries, leaked code, private diagnostics, secrets, or sensitive identifiers. All new source and patches must retain appropriate licenses.

## Handoff template for every future phase

Record: date, objective, pinned parent/source commit, patch filename and changed files; implementation reasoning and limitations; exact build steps and output hashes; named export before/after and ordinal compatibility; positive/negative/concurrency tests with counts and raw guest reports; baseline/snapshot integrity; unresolved blockers and the next smallest testable change. Update this checkpoint, README and WORKSPACE only after verification. Label untested changes explicitly and never invent results.
