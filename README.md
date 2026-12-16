# Phoenix ReactOS

An experimental, independently maintained Windows-compatible operating-system development lab based on upstream [ReactOS](https://github.com/reactos/reactos).

## Goals

- AMD64 first, a lightweight classic desktop, and control over the OS source.
- Reproducible development and isolated VM testing before any real hardware deployment.
- Investigate modern Win32 API, graphics, storage, networking and application compatibility incrementally.
- Long-term application targets include a modern browser and selected games, not promises of present support.

## Phase 1: baseline

Upstream revision: `f931465ce595b06cf24fc3134450cabfffc6bfc9`. The source is intentionally kept as a separate checkout. The initial Linux Mint AMD64 build uses a project-local Ubuntu 24.04 toolchain, CMake/Ninja, MinGW-w64 GCC 13 and QEMU/KVM. An experimental `DLL_EXPORT_VERSION=0x600` setting resolves a link-time dependency in the distribution's MinGW runtime; this does **not** make the kernel equivalent to Windows Vista or later.

See [WORKSPACE.md](WORKSPACE.md) for the baseline history and [AGENTS.md](AGENTS.md) for development guardrails. Run each command from a clean checkout on a compatible Linux host:

```bash
bash setup.sh
bash build.sh
bash launch.sh
```

The VM is isolated from networking and uses a dedicated virtual disk. Do not run this experimental OS on production hardware. Build success, boot success, application compatibility and hardware compatibility are separate milestones.

## Source and licensing

This repository tracks the development harness, notes and future reviewable patches. ReactOS and its constituent code retain their upstream licensing; do not redistribute proprietary Windows binaries, use leaked source or assume that one project's license covers all upstream components. No ISO images, virtual disks, toolchain binaries or personal data belong in this repository.
