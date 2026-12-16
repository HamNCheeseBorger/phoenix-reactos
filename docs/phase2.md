# Phase 2 — AMD64 API compatibility baseline

## Verified milestones

The unmodified baseline `f931465ce595b06cf24fc3134450cabfffc6bfc9` built with `DLL_EXPORT_VERSION=0x600`, installed, rebooted, and displayed the graphical desktop. The desktop identifies itself as ReactOS 0.4.17 AMD64 development, reporting NT 5.2 build 3790 SP3. QEMU/KVM was configured with one CPU, 2 GiB RAM, and no network interface.

The installed VM was checkpointed with internal QEMU snapshot `phase1-installed`. It was successfully restored after a CD filesystem crash. The user’s previous Windows XP and Windows 7 labs were not changed.

## First runtime test

The native AMD64 diagnostic was executed from a virtual FAT12 floppy. It dynamically queried 57 function exports in six DLLs and ran basic, non-destructive tests on selected available functions. The recorded [report](../tests/results/phase2-amd64-baseline.txt) was retrieved from the floppy after detaching it.

| Result | Count |
| --- | ---: |
| Present export | 23 |
| Missing export in loaded DLL | 32 |
| Unavailable (DLL did not load) | 2 |
| Basic behavior tests passing | 3 |
| Basic behavior tests failing | 0 |
| Behavior tests skipped (missing export) | 3 |

Passes: GetTickCount64 monotonic progress, InitializeCriticalSectionEx basic lock lifecycle, BCryptGenRandom basic result. Export presence is not proof of a correct implementation; several entries are known or possible stubs. A smoke test is not a conformance suite.

## First kernel-mode blocker: optical-media change

After hot-swapping the installation CD for a diagnostic ISO and attempting to run the executable from it, the guest displayed a 0x1E (KMODE_EXCEPTION_NOT_HANDLED) blue screen naming `cdfs.sys`. First parameter was `0x80000016` (STATUS_VERIFY_REQUIRED), and the fault address mapped using the baseline debug image to `CdRaiseStatusEx`, `drivers/filesystems/cdfs/cdprocs.h:1845`. This is an observed failure, not a proven root cause. The exception is raised deliberately by this helper: the next investigation must determine why the expected media-verification handling did not catch or process it. Serial logging did not capture a usable crash stack. No filesystem code has been modified.

Workaround: restore the original CD medium and the installed snapshot; use an offline virtual floppy to transfer tests and retrieve reports. Avoid live CD changes until the driver regression is understood. Never edit a mounted guest disk from the host.

## Next targets

1. Reproduce and isolate the CDFS media-change crash with a debug-boot capture. Compare AMD64 versus x86 and consider the structured exception handling/toolchain path, not just the CDFS caller.
2. Inspect the existing single-processor-group support in `kernel32/client/proc.c` and `ntoskrnl/ke/processor.c`. Processor-count exports are hidden at the selected export version; their current implementations have limitations. Add boundary/conformance tests before any targeted export change.
3. Investigate modern synchronization, module loader security APIs, accurate wall-clock timestamps, and process architecture queries. Do not implement security/mitigation APIs as success-returning placeholders.
4. Assess current application imports using a legitimate acquired test executable, then select the smallest meaningful functionality. Do not claim modern-browser compatibility from an export inventory.

Networking stays disabled. Testing is restricted to the isolated guest. Keep the installed snapshot and upstream baseline unchanged.
