# Phoenix ReactOS

An experimental, independently maintained Windows-compatible operating-system development lab based on upstream [ReactOS](https://github.com/reactos/reactos). The goal is a minimal native x64 OS with a classic desktop and readable, community-maintainable source, not a modified proprietary Windows installation.

**Latest verified checkpoint: Phase 3S — December 19, 2026.**

- Native AMD64 candidate booted in an isolated QEMU/KVM VM.
- All 1,039 guest checks passed, including 54 new tests and 985 reruns. Separately, all 36 host parser tests and five NX diagnostics passed.
- [Phase 3S](docs/phase3s.md) adds native snap-state queries and window notifications for controlled QEMU pause and resume. Registration requires the optional virtual power provider. Physical sleep and callback dispatch remain unsupported.
- The [Brave audit](docs/brave-x64.md) found zero missing direct normal DLL/function pairs in existing OS libraries, down from 33 initially. All 30 API-set references now resolve. The audit still found 26 missing OS export references and 30 missing-module references. Browser startup remains unverified.
- UEFI desktop reached in a separate virtual hardware experiment; NVMe, xHCI and SMP remain blockers. No physical deployment or browser launch verified.

## Start here

- [Contributor and agent handoff](docs/HANDOFF.md): pinned upstream commit, ordered patches, reproduction steps, current checkpoint and next work.
- [AGENTS.md](AGENTS.md): required guardrails and definition of done.
- [WORKSPACE.md](WORKSPACE.md): development history.
- [Test guide](tests/README.md): offline fixtures and extracting guest results.
- [Hardware target](docs/hardware-dell-precision-7730.md): future Precision 7730, not yet supported.

## Progress

| Phase | Change | New passing checks |
|---|---|---:|
| [1](WORKSPACE.md) | Pristine AMD64 ReactOS build and baseline VM | — |
| [2](docs/phase2.md) / [2B](docs/phase2b.md) | Offline probe, processor/thread architecture APIs | 15 (2B) |
| [3A](docs/phase3a.md) | PSAPI, stack, SRW, locale | 24 |
| [3B](docs/phase3b.md) | Firmware and topology | 26 |
| [3C](docs/phase3c.md) | Native registry and working set | 38 |
| [3D](docs/phase3d.md) | Precise UTC clock | 15 |
| [3E](docs/phase3e.md) | Discard private memory, virtual hardware gate | 40 |
| [3F](docs/phase3f.md) | Restricted DLL search and dependency/forwarder loading | 53 |
| [3G](docs/phase3g.md) | Native advisory page priorities, process machine information and NX diagnostics | 68 |
| [3H](docs/phase3h.md) | Native package identity parsing and unpackaged desktop query behavior | 89 |
| [3I](docs/phase3i.md) | Extended Winsock resolver, deadline and cancellation lifecycle | 40 |
| [3J](docs/phase3j.md) | Kernel-owned power request objects, counted state and cleanup | 46 |
| [3K](docs/phase3k.md) | Real bounded mapped-data section-cache prefetch | 49 |
| [3L](docs/phase3l.md) | Enforced native AMD64 DEP query and irreversible Win32k syscall restriction | 57 |
| [3M](docs/phase3m.md) | Real bounded local runtime exception callback dispatch and AMD64 startup exception fix | 42 |
| [3N](docs/phase3n.md) | Three native API-set aliases and shared process-local address-wait lifecycle | 65 |
| [3O](docs/phase3o.md) | Precise active-state interrupt clocks, native kernel-object identity and two API-set aliases | 71 |
| [3P](docs/phase3p.md) | Real registry-backed AC/DC power-scheme reads and exact power-setting alias | 96 |
| [3Q](docs/phase3q.md) | Native system DPI, real monitor scale, process registration, and exact scaling alias | 86 |
| [3R](docs/phase3r.md) | Read-only power queries, firmware and battery role selection, and the power-base API set | 80 |
| [3S](docs/phase3s.md) | Owned window subscriptions, virtual power events and native snap state | 54 |

## Architecture and build

This GitHub repository contains the harness, ordered patches, source-level tests and documentation, not a full ReactOS fork. Source is intentionally kept as a separate checkout. The upstream revision is `f931465ce595b06cf24fc3134450cabfffc6bfc9`. Replay of patches 0001–0020 was verified against the exact Phase 3S source tree using `tools/verify-patch-replay.sh`. See the handoff for reconstruction from this pin.

The initial Linux Mint AMD64 build used a project-local Ubuntu 24.04 toolchain, CMake/Ninja, MinGW-w64 GCC 13 and QEMU/KVM. The experimental `DLL_EXPORT_VERSION=0x600` setting resolves a link-time dependency in the distribution's MinGW runtime; it does not make the kernel equivalent to Windows Vista or later.

In a **new clean development directory**, first run `bash setup.sh` and `bash build.sh` for the baseline; follow the ordered patch and separate-candidate instructions in the handoff. Fresh-host end-to-end setup is not yet verified. `launch.sh` is a baseline VM launcher with network disabled, not a physical installer; use disposable diskless LiveCD guests for experimental regressions. Preserve known-good artifacts and recovery snapshots.

## Compatibility goals

Prioritize real native AMD64 API behavior, graphics, storage and networking incrementally. Long-term application targets include a modern browser and selected games. [Brave audit](docs/brave-x64.md) records the reference release and audit methodology. No claims of browser compatibility, browser security, modern GPU drivers, physical hardware readiness, or a stable daily-driver OS.

## Source and licensing

ReactOS and its constituent code retain their upstream licensing; use appropriate licensing and public specifications, do not redistribute proprietary Windows binaries, use leaked source or assume that one project's license covers all upstream components. No ISO images, virtual disks, toolchain binaries or personal data belong in this repository. Contributions should include focused patches, comments explaining why non-obvious implementation decisions are necessary, reproducible tests and honest limitations.
