# Phoenix ReactOS developer handoff

Start here if you are a human contributor or a coding agent joining the project with no prior conversation.

## Verified checkpoint (Phase 3G, 2026-12-17)

This repository is the **development harness and patch series**, not a full ReactOS source fork. The separate upstream checkout is reconstructed from the pinned base below. Do not confuse commits in this GitHub repository with commits in that source checkout.

- Base upstream: [ReactOS f931465ce595b06cf24fc3134450cabfffc6bfc9](https://github.com/reactos/reactos/commit/f931465ce595b06cf24fc3134450cabfffc6bfc9).
- Source checkout checkpoint: `4bf1465b36bdae29e937ed4d9abc1ad0bd5c50d5` on local branch `phoenix/phase3g-page-priority`; verified tree `31fbea52f92f26544392fd30e92af2a8a5588969`. This is a historical local commit ID; the same tree can be reconstructed with the patches, but locally recreated commits need not have identical IDs.
- Architecture: native AMD64 Debug, NT6 export table `DLL_EXPORT_VERSION=0x600` (not an NT6 kernel).
- Tested environment: isolated QEMU/KVM, BIOS i440fx, 1 visible CPU, 2 GiB RAM. No networking or hard disk during Phase 3G.
- All 264 targeted Phase 3 checks passed in the 3G candidate; [68 new](../tests/results/phase3g-regression.txt), [196 earlier](../tests/results/phase3g-earlier-regression.txt); [separate NX diagnostic](../tests/results/phase3g-nx-probe.txt) 5/5 matches.
- Candidate SHA-256: `66b765f0019df23797cb61c171928cb4dfe8748f90eff646e33278f25d53679e`. ISO is local only and not included in Git.
- Prior installed recovery snapshot and baseline ISO were preserved.

## Reading order

1. [AGENTS.md](../AGENTS.md): project operating rules, safety boundaries, definition of done.
2. [README.md](../README.md): goal, architecture and scope.
3. [WORKSPACE.md](../WORKSPACE.md): chronological record.
4. [Phase 3G](phase3g.md) and its linked tests, then specific older phase notes if changing their code.
5. [Brave audit](brave-x64.md), [Phase 3G audit](../tests/results/phase3g-brave-import-audit.txt), and [hardware plan](hardware-dell-precision-7730.md).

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

### Independent reproduction

Use a **new development directory**, not the existing lab with recovery data. On a compatible Linux Mint/Ubuntu 24.04 AMD64 host with git, C/C++ build tools, QEMU/KVM, mtools and xorriso already available, clone the harness. Run `bash setup.sh` to pin upstream and unpack local toolchain packages. Build the pristine baseline with `bash build.sh`, then preserve its ISO and checksum separately before changing source. The setup script refuses to overwrite a patched source checkout. The exact host package set is recorded in [toolchain-manifest.txt](../toolchain-manifest.txt); a fresh-host end-to-end setup has not been validated.

The following reconstruction sequence has been verified in an isolated Git index against the exact 3G source tree ([replay evidence](../tests/results/phase3g-patch-replay.txt)); a fresh-host end-to-end build remains unverified.

```bash
# From the NEW harness root; run in Bash.
set -euo pipefail
test "$(git -C source rev-parse HEAD)" = f931465ce595b06cf24fc3134450cabfffc6bfc9
test -z "$(git -C source status --porcelain)"
git -C source switch -c phoenix/reconstructed-3g
for patch in "$PWD"/patches/000{1,2,3,4,5,6,7,8}-*.patch; do
  git -C source apply --check "$patch"
  git -C source apply --index "$patch"
  git -C source diff --cached --check
  git -C source commit -m "Apply $(basename "$patch")"
done
```

Check the ordered patches without altering the current checkout/index with `bash tools/verify-patch-replay.sh 31fbea52f92f26544392fd30e92af2a8a5588969`. Configure your own Git identity for these local commits. If any patch fails, stop and inspect the pinned source/patch version; do not skip it, apply with fuzz, or reset an existing developer's checkout.

Build in a separate output directory or preserve the Phase 1 bootcd before rebuilding. Source `env.sh` in each new build shell. Incremental builds should explicitly regenerate the targets touched by the proposed change, including ntoskrnl/ntdll when modifying a syscall. `tests/build-api-live.sh` stages a uniquely named ISO without overwriting bootcd.iso; it only explicitly rebuilds kernel32 and assumes the other grafted files and boot artifacts are current. A patched fresh build should use the regular build pipeline (after preserving the baseline). Record actual commands, toolchain version and ISO checksum.

## Regression and evidence

See [tests/README.md](../tests/README.md) for offline test media. Use a new disposable guest with `-nic none`, no hard drive and all test media safely scoped to the project; never reuse the installed recovery snapshot for destructive tests. Do not hot-swap optical media (known CDFS crash); do not access a writable mounted floppy image from the host until after guest reports finish and the media is ejected or VM stopped. The 3F guest did not recognize a second or hot-swapped floppy; reboot with the desired cloned floppy attached at startup as drive A.

Tests must validate actual observable behavior, error paths, independent instances/handles, and lifecycle. Record failures and skips, not only successes. For export changes, compare prior named ordinals and audit the identical reference application files without executing them. Record guest-written reports and the exact ISO hash against which they ran. A static import match is not a runtime success.

## Current boundaries, work queues and design intent

- **Application:** 10 distinct direct missing normal DLL/function pairs in the pinned three-file Brave audit, down from 33 initially. Remaining APIs involve mitigation policies, prefetch, power requests, package identity, Winsock cancellation and WER. 30 API-set unresolved reference entries and 30 missing-module reference entries remain. Browser launch and browser sandbox safety have not been established.
- **Phase 3G (verified):** native page priorities are backed by an actual legacy MC_USER page-list ordering policy, with bounded PFN-locked trimming. New allocation ordering (not actual pressure-driven eviction) is demonstrated; ARM3 coverage and SMP remain unverified. Five isolated NX mapping cases behaved as expected; mitigation API exports remain absent pending actual policy enforcement.
- **Phase 3H (proposed):** inspect `PrefetchVirtualMemory` and its kernel paths or implement narrowly supported package identity queries with documented negative behavior. Add pressure and SMP tests before expanding the priority policy. Do not bypass Chromium sandbox checks or return fake success for unsupported policies.
- **Hardware:** UEFI reached the desktop in a separate Q35/OVMF test; xHCI and NVMe initialization failed, SMP still exposed a single processor. Hardware driver and multicore gates remain separate. Do not perform a physical installation or change host hardware without explicit permission.
- **Scope:** native x64 application compatibility comes first. WOW64, graphics acceleration, modern network support, multi-core stability and physical target enablement are substantial future work.
- **Security/licensing:** use public API documentation, independent implementations and appropriately licensed upstream code. No proprietary Windows binaries, leaked code, private diagnostics, secrets, or sensitive identifiers. All new source and patches must retain appropriate licenses.

## Handoff template for every future phase

Record: date, objective, pinned parent/source commit, patch filename and changed files; implementation reasoning and limitations; exact build steps and output hashes; named export before/after and ordinal compatibility; positive/negative/concurrency tests with counts and raw guest reports; baseline/snapshot integrity; unresolved blockers and the next smallest testable change. Update this checkpoint, README and WORKSPACE only after verification. Label untested changes explicitly and never invent results.
