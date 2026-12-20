# Phase 3R — Native AMD64 power queries and platform roles

The corrected LiveCD passed **985 of 985 guest checks**. The [80 new checks](../tests/results/phase3r-regression.txt) and [905 earlier checks](../tests/results/phase3r-earlier-regression.txt) all ran on the same image. The [36 host tests](../tests/results/phase3r-parser.txt) and [five NX diagnostic matches](../tests/results/phase3r-nx-rerun.txt) are separate.

## What changed

The AMD64 loader maps the exact `api-ms-win-power-base-l1-1-0.dll` contract to System32 `powrprof.dll`. Dynamic, static and forwarded calls reach the same implementation. A same-named DLL in the current directory did not replace the host, and an unknown adjacent version failed to load. See the [loader trace](../tests/results/phase3r-loader-evidence.txt).

### Platform role

The HAL reads the preferred power profile from byte 45 of the cached FADT during ACPI initialization. The parser checks the signature, revision, byte range, declared length up to 4 KiB and checksum. It ignores the reserved field on ACPI 1.0 tables and treats reserved profile values as unspecified. Only a scalar value and validity flag survive this step. The private HAL and kernel queries expose no physical address or table contents. Their numeric class is internal to Phoenix.

The first candidate, `064c04ecfa4202175afc441f1f2b82e9e4566873`, passed its tests but the original test expectations missed two public behaviors. It returned Unspecified when the firmware supplied no role and when a version 1 caller queried a tablet. The corrected implementation follows [PowerDeterminePlatformRoleEx](https://learn.microsoft.com/en-us/windows/win32/api/powerbase/nf-powerbase-powerdetermineplatformroleex) and the [legacy role query](https://learn.microsoft.com/en-us/windows/win32/api/powrprof/nf-powrprof-powerdetermineplatformrole).

| Input | Version 1 and legacy | Version 2 |
|---|---|---|
| Known firmware profile 1 through 7 | Firmware role | Firmware role |
| Slate profile | Mobile | Slate |
| Missing or unspecified profile, successful native battery query | Mobile with a battery, Desktop without one | Same |
| Failed battery query when needed, or unexpected native profile error | Unspecified | Unspecified |

Unsupported query versions return Unspecified. Firmware takes precedence. The fallback reads `SystemBatteryState` without changing privileges. It never interprets a failed read as absence of a battery.

The BIOS guest independently published a 116-byte ACPI revision 1 FADT. The private query reported that a role was unavailable. The native battery query succeeded with no battery, so both public versions returned Desktop. The restricted-token test also observed that result. The host fixture exercises the actual parser and role helper with synthetic checksummed tables, malformed input, tablet conversion, battery presence, absence and read errors. Nonzero firmware roles and a physical battery still need hardware or guest validation.

### Read-only power information

[CallNtPowerInformation](https://learn.microsoft.com/en-us/windows/win32/api/powerbase/nf-powerbase-callntpowerinformation) supports three public information levels in this AMD64 build.

| Level | Source |
|---|---|
| `SystemPowerCapabilities` | Kernel power manager's capability snapshot |
| `SystemBatteryState` | Native battery path, including the no-battery result |
| `SystemExecutionState` | Live aggregate of display and system requests from [Phase 3J](phase3j.md) |

The wrapper checks size and writable pages, passes a local aligned buffer to the kernel, and copies the defined bytes only after success. The caller must keep mappings stable throughout the call. Page preflight cannot prevent concurrent remapping. Input data, unsupported policy changes, private request classes and the legacy processor query with hardcoded limits are rejected. The processor property sheet clears the speed field on failure. The battery path now stops on an information request error.

The wrapper no longer enables shutdown or pagefile privileges. The guest compared privilege attributes before and after calls on both the process token and a restricted impersonation token. Other legacy wrappers retain their own behavior. Non-AMD64 forwarding was not tested.

## Reproducing the checkpoint

- [Patch 0019](../patches/0019-amd64-power-base.patch) combines both local 3R changes on the 3Q base `e8d9ae4503cfeb7d67535b59d610b936b78f4469`.
- Branch `phoenix/phase3r-power-base` ends at `9fef67bfaa95a7297378c1ed724d4afada411a33`. The [19-patch replay](../tests/results/phase3r-patch-replay.txt) reproduced tree `22f36c47b7964ed4f524f6d942f85e92a2008b18`.
- The local ISO is `lab/api-live-vHi4TRvL/phoenix-api-live.iso` with SHA-256 `059ec5748ba7bf0ada86757dbc3b68bb8a8dfef03505cefb2e9046171de4969a`. The repository contains the patch and evidence. It excludes boot media and application binaries.
- [Build evidence](../tests/results/phase3r-build-evidence.txt) includes tool versions and the hashes of six files extracted from the ISO and matched against build outputs. All six retained their [prior named export ordinals](../tests/results/phase3r-export-evidence.txt). No system call was added.

Use the [handoff](HANDOFF.md) to reconstruct the source. The incremental AMD64 Debug build used the NT6 export table and the existing build directory. Preserve the baseline before building.

```bash
source env.sh
cmake --build build-amd64 --target hal halmp ntoskrnl powrprof ntdll devcpux --parallel 6
bash tests/fixtures/phase3r/build.sh
bash tests/build-api-live.sh
bash tools/verify-patch-replay.sh 22f36c47b7964ed4f524f6d942f85e92a2008b18
```

Use the [offline test instructions](../tests/README.md#phase-3r-power-queries-and-platform-roles). Each disposable QEMU/KVM guest used i440fx BIOS, one CPU, 1 GiB of RAM, standard VGA, a read-only LiveCD and a private writable floppy. Networking and hard disks were absent. After the guest returned to the prompt, we stopped it before extracting the reports. We checked every pass line and terminal summary against the guest media. Phase 3M ends at its summary by design.

## Scope and rollback

The [pinned Brave audit](../tests/results/phase3r-brave-import-audit.txt) now resolves all 30 API-set references across three AMD64 images. It still counts 29 references to missing exports in existing OS libraries and 30 references to missing modules. The browser was not executed. This phase establishes neither browser sandbox readiness nor physical power transitions, idle policy, full execution-state semantics, processor throttling or multiprocessor operation.

All test guests stopped. [Recovery checks](../tests/results/phase3r-preservation.txt) cover the original boot CD, the installed snapshot, QCOW2 integrity and the previous LiveCD. To roll back, use the separate [3Q image](phase3q.md) or reconstruct through patch 0018 in a fresh checkout. Keep the installed recovery disk separate. A proposed next investigation is how USER32 could receive genuine suspend and resume events.
