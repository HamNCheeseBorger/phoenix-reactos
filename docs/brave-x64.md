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

## Phase 3N checkpoint (2026-12-18)

The same three native x64 images were re-audited with the optional --phoenix-apisets source include, which uses the actual three curated contracts implemented in the candidate's AMD64 loader. This checks each mapped System32 host's machine and export presence, not all forwarded-export chains, dynamic dependencies or API behavior.

| Category | Phase 3M | Phase 3N |
|---|---:|---:|
| Distinct missing direct normal pairs in existing OS DLLs | 0 | 0 |
| Missing normal + delay OS export references | 29 | 29 |
| Missing-module import references | 30 | 30 |
| Unresolved API-set import references | 30 | 12 |
| Explicitly mapped API-set references | 0 | 18 |
| Missing named exports in mapped hosts | not checked | 0 |

The loader contracts and real wait/wake lifecycles were separately tested by synthetic AMD64 fixtures. HSTRING and basic COM apartments use actual existing combase implementations, not full WinRT activation. This is a 60% reduction in the previously unaudited API-set reference inventory, **not** 60% browser readiness. No Brave image executed. Remaining API-set references are realtime, handles, DPI and power; missing modules include Media Foundation, DirectComposition and D3D12. See [3N audit](../tests/results/phase3n-brave-import-audit.txt) and [phase report](phase3n.md).

## Phase 3O checkpoint (2026-12-19)

Same pinned three x64 images re-audited with the actual curated source mapping. Two additional exact contracts genuinely resolve to kernel32: realtime-l1-1-1 (two precise clocks) and handle-l1-1-0 (CompareObjectHandles).

| Category | Phase 3N | Phase 3O |
|---|---:|---:|
| Distinct missing direct normal pairs in existing OS DLLs | 0 | 0 |
| Missing normal + delay OS export references | 29 | 29 |
| Missing-module import references | 30 | 30 |
| Unresolved API-set import references | 12 | 9 |
| Explicitly mapped API-set references | 18 | 21 |
| Missing named exports in mapped hosts | 0 | 0 |

The remaining 9 API-set references comprise 3 power-base, 3 power-setting, and 3 DPI/scaling. Real clock/object behavior and loader paths were exercised with synthetic AMD64 fixtures; full suspend and power APIs remain absent. This is a 70% reduction in the original unresolved API-set **reference inventory**, not a browser readiness metric. No Brave binary executed. See [3O audit](../tests/results/phase3o-brave-import-audit.txt), [phase report](phase3o.md).

## Phase 3P checkpoint (2026-12-19)

The identical pinned three native x64 images were audited with the actual source mapping. The exact power-setting-l1-1-0 contract resolves to powrprof, which now genuinely reads legacy user policy and returns typed AC/DC values and a locally scoped scheme GUID.

| Category | Phase 3O | Phase 3P |
|---|---:|---:|
| Distinct missing direct normal pairs in existing OS DLLs | 0 | 0 |
| Missing normal + delay OS export references | 29 | 29 |
| Missing-module import references | 30 | 30 |
| Unresolved API-set import references | 9 | 6 |
| Explicitly mapped API-set references | 21 | 24 |
| Missing named exports in mapped hosts | 0 | 0 |

Remaining API-set references: three power-base and three DPI. The 80% reduction is static reference inventory progress, not browser readiness. Synthetic guest tests prove the specified read-only settings, not full power policy or the browser. No Brave image executed. See [3P audit](../tests/results/phase3p-brave-import-audit.txt) and [phase report](phase3p.md).

## Phase 3Q checkpoint (2026-12-19)

The identical three pinned x64 images were audited using the actual source map. The exact scaling-l1-1-1 contract now resolves to shcore; its three imported functions work for the native system-awareness model, backed by actual logical DPI and shared process registration, not per-monitor/unaware emulation.

| Category | Phase 3P | Phase 3Q |
|---|---:|---:|
| Distinct missing direct normal pairs in existing OS DLLs | 0 | 0 |
| Missing normal + delay OS export references | 29 | 29 |
| Missing-module import references | 30 | 30 |
| Unresolved API-set import references | 6 | 3 |
| Explicitly mapped API-set references | 24 | 27 |
| Missing named exports in mapped hosts | 0 | 0 |

Remaining API-set references: three power-base. The 90% reduction is static reference inventory progress, not browser readiness. Synthetic offline tests verify the stated native system-DPI subset. No Brave image executed. See [3Q audit](../tests/results/phase3q-brave-import-audit.txt) and [phase report](phase3q.md).

## Phase 3R checkpoint (2026-12-19)

The same three AMD64 files matched the pinned ZIP byte for byte. One delay import in `brave.exe` and two in `chrome.dll` use the power-base contract. The exact `api-ms-win-power-base-l1-1-0.dll` mapping resolves them through `powrprof.dll`. The [offline fixtures](phase3r.md) exercise the supported power queries and platform roles.

| Import inventory | Phase 3Q | Phase 3R |
|---|---:|---:|
| Direct missing normal pairs in existing OS DLLs | 0 | 0 |
| Missing OS export references, including delay imports | 29 | 29 |
| Missing-module references | 30 | 30 |
| Unresolved API-set references | 3 | 0 |
| Mapped API-set references | 27 | 30 |
| Missing named exports in mapped hosts | 0 | 0 |

The [static report](../tests/results/phase3r-brave-import-audit.txt) counts references across the three images. It does not establish general API-set coverage, dynamic dependencies, browser startup or sandbox behavior. No browser binary was executed.

## Phase 3S checkpoint (2026-12-19)

The files in the original AMD64 ZIP matched the three audit inputs byte for byte. The [static report](../tests/results/phase3s-brave-import-audit.txt) now resolves three additional delayed imports from `chrome.dll` in USER32. They are `IsWindowArranged`, `RegisterSuspendResumeNotification` and `UnregisterSuspendResumeNotification`. The [phase report](phase3s.md) describes native snap state and the optional QEMU power provider. No Brave component was run.

| References across the three images | 3R | 3S |
|---|---:|---:|
| Missing direct normal pairs in existing OS DLLs | 0 | 0 |
| Missing USER32 exports among 231 delayed imports in chrome.dll | 11 | 8 |
| Missing OS export references overall | 29 | 26 |
| Missing-module references | 30 | 30 |
| Mapped API-set references | 30 | 30 |
| Unresolved API-set references | 0 | 0 |

### Remaining USER32 work

Review of `win32ss/user/user32/user32.spec` and the optional implementation in `win32ss/user/user32_vista/wine` at the 3S source tree found the following gaps. These eight functions remain outside the AMD64 0x600 export table.

| Functions | Current implementation | Prerequisite for a useful test |
|---|---|---|
| `GetPointerDevices`, `GetPointerDevice` | `misc.c` always reports an empty count or fails with a supplied buffer. The single-device entry is a spec stub. | Enumerate eligible devices from actual input state and verify count, buffer capacity, stable identity and removal. |
| `RegisterPointerDeviceNotifications` | `misc.c` returns success without registration. | Deliver a real device change to an owned window and verify cleanup. |
| `GetPointerType`, `GetPointerPenInfo` | `misc.c` labels nonzero IDs as mouse. Pen information is a spec stub. | Track live pointer IDs, type and pen samples. Reject expired or wrong-type IDs. |
| `CloseTouchInputHandle` | `input.c` returns an unimplemented error. | Establish ownership and lifetime of real touch packets, including double close. |
| `GetWindowDisplayAffinity`, `SetWindowDisplayAffinity` | `win.c` reports `WDA_NONE` for non-null arguments or rejects changes. | Check ownership and window type, then prove capture behavior before accepting a protection request. |

A name match says nothing about runtime coverage. A standard guest without an active provider rejects suspend registration. Dynamic dependencies, browser startup, isolation and graphics remain unverified.
