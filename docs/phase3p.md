# Phase 3P — genuine legacy-profile power scheme reads

Date: 2026-12-19. Parent source: `34fcf8bb8703a27d606ebd8d3049f895e0d837e2`. Source commit `799a85504fed89b144a9d90f29f5f2fb39b03925`, tree `bea40c4f8a3cfa0ffe7407d4f07a161c2a29a5f9`; [patch 0017](../patches/0017-amd64-power-scheme-read.patch). The GitHub harness is separate from the source checkout.

## Design

The pinned ReactOS has an actual numeric power-plan store: the current user's Control Panel\\PowerCfg\\CurrentPowerPolicy and PowerPolicies\\N\\Policies (USER_POWER_POLICY). Its Vista+ PowerGetActiveScheme and PowerReadAC/DCValue were stubs, and the index helpers erroneously reported success without populating data.

- On every read, resolve the current profile through RegOpenCurrentUser, open only read-access handles, capture the real numeric scheme and validate the binary type, exact size and revision. Decimal ID parsing is bounded to the legacy nonnegative signed 32-bit range and accepts the terminator omitted by the existing legacy writer; reject malformed/overflow/empty/noncanonical values. Release every registry handle on all paths.
- Stable scheme GUID namespace: `{NNNNNNNN-7c51-4bea-b19d-504858505752}` where N is the legacy scheme ID in hex. This is Phoenix-specific, scoped to the caller's actual profile; neither Windows built-in scheme aliases nor cross-user/machine GUID portability is claimed. PowerGetActiveScheme confirms that the active user policy exists and returns a real caller-owned LocalAlloc allocation (LocalFree).
- PowerReadACValue, PowerReadDCValue and their index variants retrieve typed DWORD timeout seconds for three documented group/setting pairs: display idle, disk idle, and sleep idle. Sleep reads reject a nonzero legacy timeout whose action is not PowerActionSleep. Zero is a configured disabled timeout, not fallback data.
- Honor optional type/size-only queries, exact output size, ERROR_MORE_DATA with unchanged data buffer if insufficient, and reject invalid reserved root/required GUIDs, unknown scheme or setting, malformed policy or invalid caller buffer. No profile write or privilege adjustment is performed. Caller GUIDs, input sizes and output buffers undergo committed-page span preflight (VirtualQuery), with explicit read/write protections and cross-region handling. Copy is in user space; no page-protection changes or privileges are used. The caller must keep memory mapped and stable for the call: no atomic protection against concurrent remapping, nor transactional multiple outputs.
- The previously fake-success PowerSetActiveScheme and PowerWriteAC/DCValueIndex now return ERROR_CALL_NOT_IMPLEMENTED. No new setter, physical power action, ACPI/MMIO, idle enforcement, battery estimation or platform-role guessing is attempted. The API reports configured policy, not verified physical power state or enforcement. Existing unrelated legacy APIs and other power stubs remain untouched.
- Map only the exact api-ms-win-power-setting-l1-1-0 AMD64 contract to genuine System32 powrprof. Power-base and DPI are unresolved. No full API-set schema or power scheme enumerator is implemented.

Public contract references: [PowerGetActiveScheme](https://learn.microsoft.com/windows/win32/api/powersetting/nf-powersetting-powergetactivescheme), [PowerReadACValue](https://learn.microsoft.com/windows/win32/api/powersetting/nf-powersetting-powerreadacvalue), [PowerReadDCValue](https://learn.microsoft.com/windows/win32/api/powersetting/nf-powersetting-powerreaddcvalue), [display idle](https://learn.microsoft.com/windows-hardware/customize/power-settings/display-settings-display-idle-timeout), [disk idle](https://learn.microsoft.com/windows-hardware/customize/power-settings/disk-settings-disk-idle-timeout), [sleep idle](https://learn.microsoft.com/windows-hardware/customize/power-settings/sleep-settings-sleep-idle-timeout). Source retains appropriate upstream licenses.

## Build and validation

- Native AMD64 Debug, DLL_EXPORT_VERSION=0x600. Explicit build of powrprof and ntdll, then unique LiveCD staging. Candidate `lab/api-live-9T2qBdCW/phoenix-api-live.iso`, SHA-256 `99b750c1a03f5c8e2e01c920bdf3df1ca379313ada4260eb36493877f750a97d`. [Build evidence](../tests/results/phase3p-build-evidence.txt). The initial guest crashed during inaccessible-pointer validation; [preliminary crash evidence](../tests/results/phase3p-preliminary-regression.txt) records the failure, not invented pass counts. A second candidate using native checked VM copy entered the kernel debugger on the protected page; the final implementation preflights page protections and copies in user space, testing no-access, read-only and cross-boundary outputs. Neither user-mode unwind nor kernel copy was changed.
- [PE export evidence](../tests/results/phase3p-export-evidence.txt): powrprof 37, ntdll 1837, exact previous name/ordinal tables preserved; no new syscall.
- [New guest checks](../tests/results/phase3p-regression.txt): 96 passed. The synthetic test independently reads the actual native default policy, creates two disposable per-user registry profiles with different AC/DC values, switches the active stored ID, edits a stored value, and verifies no stale/canned data. It tests size negotiation, pointer/argument errors, failed setters, malformed policy/type/revision/ID, unknown scheme/setting, local allocation/free, static/dynamic/forwarded imports, CWD poison rejection and restores the original registry value/deletes the fixture keys inside the diskless guest.
- [Prior phase reruns](../tests/results/phase3p-earlier-regression.txt): 723/723, giving 819/819 targeted behavior checks and [5/5 separate NX diagnostics](../tests/results/phase3p-nx-rerun.txt).
- [Static audit](../tests/results/phase3p-brave-import-audit.txt): 24 mapped API-set references, zero missing named mapped host exports, 6 unresolved (9 previously); 29 missing OS and 30 missing module references, 0 distinct direct missing normal OS pairs. No Brave image executed.
- [Loader evidence](../tests/results/phase3p-loader-evidence.txt), [patch replay](../tests/results/phase3p-patch-replay.txt), [baseline and recovery preservation](../tests/results/phase3p-preservation.txt).

## Reproduction

Source env.sh, explicitly build the changed modules and stage an independent test ISO and floppy:

~~~bash
source env.sh
cmake --build build-amd64 --target powrprof ntdll --parallel 6
bash tests/build-api-live.sh
bash tests/fixtures/phase3p/build.sh
~~~

Run a disposable offline QEMU/KVM AMD64 LiveCD guest (i440fx BIOS, one CPU, 1 GiB, -nic none, no hard disk). The regression intentionally modifies **only the disposable guest's** test power profile records; never run it on the host or a persistent VM installation.

~~~text
cmd /k a:\phx3p.exe a:\phx3p.txt
~~~

Stop the guest before extracting reports from the writable FAT12 image. Boot previous fixtures on the same ISO. Preserve baseline bootcd.iso and the phase1-installed snapshot.

## Boundaries and next phase

Only three legacy user-configured timeout values and their read/lifecycle semantics are supported. No Windows canonical power scheme GUIDs, writes, full power scheme or policy APIs, physical sleep, battery behavior, ACPI platform role or DPI virtualization. Power-base (CallNtPowerInformation and PowerDeterminePlatformRoleEx) requires real kernel capability/security review. Phase 3Q should investigate real system DPI querying/scaling prerequisites or a narrow read-only power-base path without bypassing privileges. Browser safety/runtime, actual graphics, network, SMP and bare metal remain unverified.
