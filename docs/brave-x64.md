# Native x64 Brave import audit

The project prioritizes native AMD64 applications. WOW64 and 32-bit installers are not the immediate focus.

Using the official Brave release `v1.101.63`, the Windows x64 ZIP asset was acquired on the Linux development host; SHA-256 verified against GitHub release asset metadata: `55bb94b9230092714b6db6f211a4a2acc836e3f0b6789cd858b9012db0291fe7`. Source: https://github.com/brave/brave-browser/releases/tag/v1.101.63 . No application binaries were executed or uploaded.

The static audit checked normal and delay-import tables of three native PE32+ AMD64 images: brave.exe, chrome.dll, chrome_elf.dll. System DLL names were mapped using the exact build's boot CD graft manifest; bundled DLLs were indexed separately. See [audit tool](../tools/pe-import-audit.py) and [report](../tests/results/brave-x64-import-audit.txt).

**Original baseline inventory:**

| Category | Import references |
| --- | ---: |
| Resolved named/ordinal OS exports (not behavior checked) | 1,784 |
| Missing exports in existing OS DLLs | 81 |
| Missing DLL import references | 30 |
| API-set resolution not tested | 30 |
| Bundled DLL export references | 21 |
| Normal import references missing exports | 52 |
| Distinct normal missing DLL/function pairs | 33 |

The 52 normal import references constitute the first static loader blockers. The 33 distinct pairs include K32 process-status wrappers, current thread stack limits, firmware/locale functions, memory management, networking, thread/process information, and security mitigation/loader policies. Prioritize well-defined existing process-status implementations and then test real behavior. Do **not** bypass browser sandbox requirements, fake mitigation support, disable DLL loading security, or treat delay-imports as unnecessary; actual application runtime behavior is unverified. Forwarded-export chains, dynamic imports, transitive imports, API-set contracts, and subsystem requirements need additional verification.

The installed baseline guest remains isolated and unchanged. The user selected native 64-bit applications as the main scope.

## Phase 3M checkpoint (2026-12-18)

The identical three Brave files were statically audited against the corrected AMD64 candidate:

| Category | Original | Phase 3M |
|---|---:|---:|
| Distinct missing direct normal pairs in existing OS DLLs | 33 | 0 |
| Missing normal + delay export references in existing OS DLLs | 81 | 29 |
| Missing-module import references | 30 | 30 |
| Unresolved API-set import references | 30 | 30 |

The real, scoped runtime exception callbacks and corrected native startup exception handlers remove the final direct normal OS export blocker from the original three-image inventory. This is not full Windows WER, proof of API parity, a successful Brave launch, or a validated sandbox. Delay imports, transitive imports, API-set resolution, missing modules and dynamically resolved APIs remain.

See [3M static audit](../tests/results/phase3m-brave-import-audit.txt), [3M phase notes](phase3m.md) and [agent handoff](HANDOFF.md).
