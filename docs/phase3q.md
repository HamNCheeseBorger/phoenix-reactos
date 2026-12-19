# Phase 3Q — native AMD64 system DPI and process awareness

## Objective and verified boundary

Add the exact scaling API-set contract required by the pinned Brave import inventory using real native display-device information and a shared process lifecycle. ReactOS's NT5-derived GUI currently uses system-native coordinates; no DPI virtualization, per-monitor coordinate transformations, manifest-aware default or WM_DPICHANGED infrastructure has been implemented. Accordingly, system-aware is the supported model from process startup. Unaware, per-monitor and raw/ angular DPI requests do not return false success.

- Source parent: `799a85504fed89b144a9d90f29f5f2fb39b03925` (3P).
- Source commit: `e8d9ae4503cfeb7d67535b59d610b936b78f4469`, tree `435eb3d706f798df15412a33da3b4b63b377ec92`; branch `phoenix/phase3q-system-dpi`.
- Ordered patch: [0018 amd64 system DPI](../patches/0018-amd64-system-dpi.patch).
- AMD64 Debug, NT6 export table, same pinned upstream/toolchain.
- Offline QEMU/KVM i440fx BIOS, one vCPU and 1 GiB RAM, std VGA; diskless except for read-only LiveCD and writable disposable fixture floppy.
- Local candidate ISO: `lab/api-live-g4Qrp4Sk/phoenix-api-live.iso`; SHA-256 `d48d692c54ef026377389bb14a96dcf645609c53e4aae1956b01eb0b2b374299` (not distributed).
- **86/86 new + 819/819 earlier = 905/905 targeted checks**, plus five NX diagnostic matches.

## Design

- Win32k private scalar calls run under the existing exclusive USER lock. They validate monitor handles with the USER object table and read actual primary or monitor PDEV GDIINFO logical pixel density, not hardcoded DPI or guessed panel density. A missing device or invalid density is not replaced with a synthetic result. Effective monitor DPI follows the native system DPI; horizontal and vertical values come from the same primary PDEV. Window/system query returns horizontal DPI; window query validates HWND.
- The per-process USER record holds a one-way registration lock. First successful system-aware declaration or allocation of an HWND closes registration; destruction does not reopen it. This is shared across shcore, user32 and the legacy setter, not per DLL or thread. The common native system-aware query is independent of whether the process explicitly declared its awareness; there is no NT6-style implicit unaware default. Only a system-aware declaration can succeed, and only before this lock closes.
- Explicit process handles are referenced with caller mode, process object type and PROCESS_QUERY_INFORMATION. No privilege bypass, no modification of another process, no pointer handed to win32k. Valid explicit, pseudo and null process handle queries are tested; this is not a full Windows access-rights parity claim.
- Monitor scale selects the nearest supported DEVICE_SCALE_FACTOR to actual horizontal logical density divided by 96, ties lower. The guest has a single 96-DPI screen; non-96, multi-monitor and hotplug behavior remains unverified. Angular/physical EDID DPI not inferred.
- Small user buffer spans are validated against committed, writable, non-guard mappings before publication, including both monitor outputs before writing either; overlapping outputs are rejected. This is a preflight following the documented AMD64 exception-handling limits, not a guarantee against concurrent remapping or a general exception recovery facility.
- Curated AMD64 alias `api-ms-win-shcore-scaling-l1-1-1.dll` maps exactly to System32 shcore; no wildcard/version fallback. Existing named ordinals are retained; the seven new active user32 exports are appended. No new syscall number; private one-param routine IDs are not Windows ABI.

Reference contracts: [GetDpiForMonitor](https://learn.microsoft.com/en-us/windows/win32/api/shellscalingapi/nf-shellscalingapi-getdpiformonitor), [GetScaleFactorForMonitor](https://learn.microsoft.com/en-us/windows/win32/api/shellscalingapi/nf-shellscalingapi-getscalefactorformonitor), [SetProcessDpiAwareness](https://learn.microsoft.com/en-us/windows/win32/api/shellscalingapi/nf-shellscalingapi-setprocessdpiawareness), [GetProcessDpiAwareness](https://learn.microsoft.com/en-us/windows/win32/api/shellscalingapi/nf-shellscalingapi-getprocessdpiawareness). These describe the intended public interface; this patch deliberately implements the narrower native coordinate model.

## Build and evidence

```bash
source env.sh
cmake --build build-amd64 --target win32k user32 user32_vista shcore ntdll --parallel 6
bash tests/fixtures/phase3q/build.sh
bash tests/build-api-live.sh
bash tools/verify-patch-replay.sh 435eb3d706f798df15412a33da3b4b63b377ec92
```

- [New guest report](../tests/results/phase3q-regression.txt): direct dynamic/static/forwarded alias requests including poison shadow and adjacent-version rejection; actual screen and monitor GDI measurements; system and HWND queries; unsupported modes; inaccessible and overlapping output spans; handle access; 8-thread registration race; independent child process lifecycle, late declaration after create/destroy, legacy/context setter and shim agreement.
- [Earlier guest reports](../tests/results/phase3q-earlier-regression.txt), [NX rerun](../tests/results/phase3q-nx-rerun.txt), [build](../tests/results/phase3q-build-evidence.txt), [export ordinals](../tests/results/phase3q-export-evidence.txt), [loader](../tests/results/phase3q-loader-evidence.txt), [patch replay](../tests/results/phase3q-patch-replay.txt), [baseline integrity](../tests/results/phase3q-preservation.txt).
- [Identical pinned Brave audit](../tests/results/phase3q-brave-import-audit.txt): 27 explicitly mapped API-set references, 3 unresolved (power-base), 0 missing exports in mapped hosts; 29 missing normal+delay OS export references, 30 missing-module references. No Brave binary executed.

## Limitations and next steps

System-native UI is not a full modern per-monitor DPI implementation; no DPI-aware application manifests, metrics virtualization, per-thread context, DPI-change messages or full scaling APIs. The existing GetScaleFactorForDevice stub is outside this patch. No display-driver, accelerated graphics, hardware installation, multi-CPU, alternate architecture, or browser sandbox readiness claim. Test alternate logical density through native display configuration and multiple monitors when stable, then add actual coordinate machinery only with its own verified tests. Next scoped application prerequisite: investigate the last three power-base references, including actual data sources and access checks, not fabricated power platform roles. Continue auditing missing delay imports and modules before attempting an offline browser launch. Preserve baseline and recovery snapshot; to roll back use the 3P source checkout and separately staged 3P ISO, not the live recovery media.
