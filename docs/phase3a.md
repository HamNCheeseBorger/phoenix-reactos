# Phase 3A — Native x64 Brave loader compatibility

## Source and build

- Base: phase 2 commit `1a446be35b53f989a38c6cb5cee0a1e71532c6d4`.
- Local branch `phoenix/phase3a-native`, commit `99eb3604d63e60c7ebf974016d9b557011fa8927`.
- Patch: [0002-psapi-stack-srw-locale.patch](../patches/0002-psapi-stack-srw-locale.patch).
- AMD64 debug target, DLL_EXPORT_VERSION=0x600. Successful kernel32 build; 1,258 earlier named export ordinals unchanged, 11 new named exports.
- Seven K32 process-status aliases use the existing implementations rather than returning fake success: enumeration, mapped filename, module filenames A/W, module information, performance information, process memory information.
- ResolveLocaleName uses the existing implementation. TryAcquireSRWLockExclusive forwards to the real ntdll_vista implementation on 0x600. GetThreadGroupAffinity uses the actual single-group kernel query and rejects a null output. GetCurrentThreadStackLimits reports TEB DeallocationStack and StackBase.
- Separate live ISO SHA-256: `5ab7feb10850be0c14e825efeeb1b39c01a83ab09bce9591b49c180b4d18ebc4`. Booted successfully in QEMU/KVM with no network or hard disk, 2 configured virtual CPUs and 2 GiB memory; not an SMP validation. Original installed VM remained running and unchanged. Test floppy was attached at boot, then ejected after the regression completed before extracting its report.

## Results

The [native AMD64 regression source](../tests/phase3a-regression.c) dynamically resolves the new APIs and checks real behavior. [Guest-written report](../tests/results/phase3a-regression.txt): **24 PASS, 0 FAIL, 0 SKIP**, process reports 64 bits. Checks include real module and memory data, invalid parameters, locale round-trip, actual stack allocation and independent worker stack, SRW lock contention/reacquisition, and group-zero affinity. This is targeted regression coverage, not complete conformance.

Repeat of the [Brave import audit](../tests/results/phase3a-brave-import-audit.txt) of v1.101.63 native x64 brave.exe, chrome.dll and chrome_elf.dll:

| Static metric | Before | After |
| --- | ---: | ---: |
| Distinct missing normal DLL/export pairs | 33 | 22 |
| Missing normal export references | 52 | 32 |
| Missing normal and delay exports in existing OS DLLs | 81 | 61 |
| Unresolved API-set references | 30 | 30 |
| Missing DLL references | 30 | 30 |

This measures direct static imports, not transitive dependencies, dynamic imports, forwarding or application behavior. Brave has **not** been launched or validated. No proprietary software artifacts are included.

## Next work

- Implement real processor topology, firmware and high-resolution time queries with dedicated behavior tests.
- K32QueryWorkingSetEx is not an alias-only fix: the required kernel memory information class is missing; implement actual working-set queries.
- Investigate remaining native registry, thread/process information, loader policy, mitigation, networking and power APIs. Do not fabricate successful security features or disable sandboxing.
- CDFS media-change crash, correct WaitOnAddress/wake semantics, real SMP and modern graphics/network remain open. Avoid hot-swapping CD media until diagnosed.
