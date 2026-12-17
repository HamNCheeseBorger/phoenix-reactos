# Phase 3F — Restricted native AMD64 DLL search policy
2026-12-17. Parent: bf763cb6b56a3fba109200dd9eaeab4ca1136763 (3E).
Source branch: phoenix/phase3f-dll-search-policy.
Source commit: 7f5f54a10e0ee7fc3678204ec6d07839d10cba88.
Patch: patches/0007-amd64-dll-search-policy.patch.

## Implemented
- Real SetDefaultDllDirectories, AddDllDirectory and RemoveDllDirectory exports in kernel32; previous export ordinals preserved.
- NTDLL owns process default policy, canonical absolute directory tokens, monotonic opaque registration cookies, and load-scoped immutable path snapshots protected by the recursive loader lock.
- Explicit modern LoadLibraryEx search flags override the process defaults; DEFAULT_DIRS expands to application, user and System32. DLL_LOAD_DIR requires an explicit absolute file name and supplies its directory for dependency resolution. User directories include the SetDllDirectory token and registered additional directories.
- Legacy search remains available before policy opt-in. A restricted empty search explicitly refuses bare relative filesystem lookup instead of allowing RtlDosSearchPath_U to fall back to the current directory.
- Native loader default lookup and nested static forwarders inherit the active restricted snapshot. Dynamic GetProcAddress forwarders with no active enclosing load use the current process policy. Restricted data-file loading uses the explicit search path.
- Add/remove and path computation synchronize with loading; invalid flags and stale cookies fail. No changes to the upstream x86 export surface.

## Tests and evidence
Built native AMD64 ntdll and kernel32 with the existing GCC 13-posix / Ninja toolchain, DLL_EXPORT_VERSION=0x600. Staged a separate LiveCD; original ISO not replaced. Candidate ISO: lab/api-live-Ji7t0zpj/phoenix-api-live.iso.
SHA-256: 74063cb7bcbb209bc9060ee6c313bc07bfb987ba3be72cf4f67b66edef1f41a7.
Isolated QEMU BIOS VM: 1 CPU, 2 GiB RAM, no network, no hard disk; writable disposable test floppy. Desktop and test program reached successfully.
53/53 new runtime checks passed, zero failures/skips: tests/results/phase3f-regression.txt.
All 143 earlier Phase 3 checks reran on the same candidate: 3A 24/24, 3B 26/26, 3C 38/38, 3D 15/15, 3E 40/40, for a combined 196/196 runtime checks, zero failures/skips. Reports in tests/results/phase3f-earlier-regression.txt; second floppy and hot swap were not recognized, so the earlier suite ran after reboot with its cloned floppy mounted as the primary drive. The test VM was stopped and its media ejected after verification.
Distinct tiny native DLL fixtures are built with tests/fixtures/phase3f/build.sh; same-base selection distinguishes application/user/CWD/PATH copies via marker values. Tests additionally exercise ordinary and forwarded imports, explicit DLL_LOAD_DIR, empty policies, native LdrLoadDll, datafile, invalid combinations and concurrent directory updates. The deliberate negative loads returned ERROR_MOD_NOT_FOUND/ERROR_INVALID_PARAMETER; native status STATUS_DLL_NOT_FOUND.
Built export audit: previous kernel32 1276 named exports/ordinals unchanged plus 3, previous NTDLL 1820 unchanged plus 6. Brave static normal missing DLL/function pairs 14 -> 13 (33 at initial audit). Normal missing-export reference count 21 -> 19; normal plus delay missing-export references in present DLLs 50 -> 48. 30 unresolved API-set references and 30 missing-module references remain. These are references, not counts of unique APIs. See tests/results/phase3f-brave-import-audit.txt.
Original bootcd SHA-256 verified; phase1-installed snapshot verified. No physical hardware or host OS changes.

## Scope / known limitations
This is opt-in AMD64 behavior, not a complete Windows loader emulation or a guarantee against every possible DLL hijack. Restricted relative names must be bare file names; relative subdirectories, rooted/drive-relative names and unsupported modern flags are rejected. Absolute caller paths, preloaded modules and KnownDLL behavior remain distinct from filesystem directory search. Explicit native caller-supplied paths remain caller-controlled. The per-load snapshot covers dependency and forwarder resolution during that load, not later dynamic GetProcAddress forwarders when no active load exists. Search ordering across multiple user registrations is not promised. Directory lengths are bounded by the existing resolver's MAX_PATH behavior. No comprehensive reparse-point, side-by-side, API-set, malformed input, lifetime/unload, or SMP validation has been performed. This does not establish Brave launch or browser safety.
Separate hardware support gates carried from 3E: xHCI and NVMe initialization failures, APIC UP HAL exposing one processor, real Precision 7730 deployment still deferred. No physical deployment, networking, passthrough or host disk changes undertaken in 3F.

## Rollback
Baseline and prior candidate remain untouched; local source parent is the 3E checkpoint. Can switch back to the prior source branch/commit in a clean worktree and rebuild. Do not revert or overwrite the original baseline ISO.

## References
https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-setdefaultdlldirectories
https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-adddlldirectory
https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-loadlibraryexw
https://learn.microsoft.com/en-us/windows/win32/dlls/dynamic-link-library-search-order
