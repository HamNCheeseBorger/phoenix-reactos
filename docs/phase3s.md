# Phase 3S — AMD64 window power notifications and snap state

On December 19, 2026, the AMD64 LiveCD passed **1,039 guest checks**. The [54 new checks](../tests/results/phase3s-regression.txt) ran alongside [985 earlier checks](../tests/results/phase3s-earlier-regression.txt) on the same ISO. The [36 host parser checks](../tests/results/phase3s-parser.txt) and [five NX diagnostic matches](../tests/results/phase3s-nx-rerun.txt) are separate.

**Power support requires the optional QEMU adapter.** The tested events cover a virtual machine that the controller actually pauses and continues. There is no physical ACPI sleep or hibernation implementation. A normal boot without a provider rejects registration. The window arrangement query works independently.

## What an application can do

| AMD64 USER32 entry | Ordinal | Verified behavior |
|---|---:|---|
| [RegisterSuspendResumeNotification](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-registersuspendresumenotification) | 763 | Register an owned HWND with flag zero, including a message-only window. Each registration gets an independent opaque handle. |
| [UnregisterSuspendResumeNotification](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-unregistersuspendresumenotification) | 764 | Remove a live registration in the same process. Only one of two concurrent removals can succeed. |
| [IsWindowArranged](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-iswindowarranged) | 765 | Read the native win32k snap state. Win+Left returns true. Manual half-screen sizing, minimized and maximized windows return false. |

A valid provider queues [WM_POWERBROADCAST](https://learn.microsoft.com/en-us/windows/win32/power/wm-powerbroadcast) with `PBT_APMSUSPEND` before the pause and `PBT_APMRESUMEAUTOMATIC` after confirmed continuation. Both use a zero payload. Two live registrations on one HWND receive one message per event. Removing the final registration while suspended prevents a subsequent resume from being queued there. Already queued messages can still be dispatched. The application must pump its queue.

| Condition | Result |
|---|---|
| Missing, destroyed or broadcast window | `ERROR_INVALID_WINDOW_HANDLE` on registration |
| Another process owns the window | `ERROR_ACCESS_DENIED` |
| No provider or USER32 callback mode | `ERROR_NOT_SUPPORTED` |
| Service flag or unknown flags | `ERROR_INVALID_PARAMETER` |
| New registration while preparing | `ERROR_BUSY` |
| Stale, foreign or null registration handle | `ERROR_INVALID_HANDLE` |
| Per-process limit of 64, global limit of 256 or exhausted sequence | `ERROR_NO_SYSTEM_RESOURCES` |

The POWRPROF callback entry points return `ERROR_NOT_SUPPORTED` and leave the output handle untouched. The change removes the previous placeholder success. No callback descriptor is dereferenced. The callback failure behavior also affects other builds that compile these implementations. Only AMD64 was built and tested.

## Implementation and event source

[Patch 0020](../patches/0020-amd64-user-power.patch) changes eight source files. The USER32 spec and optional Vista implementation append the exports and reuse `NtUserCallOneParam`. The header `win32ss/include/phoenix_sleep.h` defines the private calls and provider contract. Win32k handles those calls in `simplecall.c`, tracks subscriptions and delivery in `power.c` and `power.h`, and removes them in `window.c` before handle reuse. `dll/win32/powrprof/powrprof.c` rejects unsupported callbacks. No new syscall is needed.

At this pinned revision, `NtSetSystemPowerState` in `ntoskrnl/po/power.c` invokes a state callback before it distinguishes shutdown. It has no paired, confirmed wake path for sleep. Treating that callback as a full transition would generate false notifications. The implementation therefore accepts one trusted kernel provider on a named executive callback object. A prepare opens a transition. Only the attached provider may resume, abort or detach. Abort clears the pending state without emitting a wake. Detach invalidates all registrations. An exclusive USER lock protects state, lookup and teardown. The provider posts scalar messages without invoking application code under that lock.

The [guest driver](../tools/qemu-power/adapter.c) is a demand-start service on a disposable floppy. It reads dedicated emulated COM2, with a timeout for an unattended controller. The [controller](../tools/qemu-power/controller.py) uses two local Unix sockets in an owner-only directory. It verifies the guest name and running state, requests prepare, checks the QMP STOP event and paused state, continues the VM, then checks RESUME and running state before requesting automatic wake. It attempts to continue the VM even if the paused-state check fails. COM1 contains diagnostic markers. No driver is added to the normal boot image.

The adapter trusts the dedicated controller and serial endpoint. It cannot independently authenticate host state. Use only the [isolated launcher](../tools/qemu-power/launch.sh) with the local test guest. Pausing QEMU outside this controller does not trigger the protocol. There is no user-activity wake classification, physical power management, sleep-time accounting, guaranteed delivery to a hung application, SMP validation or multi-session validation.

## Failures and verification

The guest driver first needed a declaration for the kernel wait routine missing from the local DDK headers. The [first integrated test](../tests/results/phase3s-initial-regression.txt) then passed 53 checks and failed service unload. The I/O manager clears the legacy-driver flag if DriverEntry creates no device object. The adapter now owns one unnamed device with no user interface. Its unload routine joins the worker, releases the callback object and deletes the device. The next three independent guest runs produced identical 54-pass reports. One used the controller's timed mode without waiting for any application markers. The final run used the published launcher in headless mode. The [transition evidence](../tests/results/phase3s-transitions.txt) records both modes. Repeated tests count once.

The host input helper changed while four earlier suites were finishing. Their guest reports had completed. After verifying the command prompts, the separate NX diagnostic was run in the 3G guest. All reports were read with mtools after VM exit and compared with the extracted evidence. The [baseline, prior ISO and recovery disk](../tests/results/phase3s-preservation.txt) passed integrity checks.

All 762 previous USER32, 37 POWRPROF and 216 win32k named ordinals were preserved. See the [export comparison](../tests/results/phase3s-export-evidence.txt) and [build hashes](../tests/results/phase3s-build-evidence.txt). The [Brave audit](brave-x64.md#remaining-user32-work) finds eight remaining USER32 references and 26 missing OS export references overall. The reference browser was never launched.

## Reproducing the checkpoint

Start with the [handoff](HANDOFF.md) and its pinned upstream revision. Apply patches 0001 through 0020 in order in a fresh source checkout. The local source branch is `phoenix/phase3s-user-power`, parent `9fef67bfaa95a7297378c1ed724d4afada411a33`, commit `9cfd4e7c5e061b4d7f325087e3b9a1fa311b6d21`. Its [replayed tree](../tests/results/phase3s-patch-replay.txt) is `01b06b217415d4a7148166167f19f6d786f297a5`. Source and harness commits are separate.

The following commands use the existing AMD64 Debug build with `DLL_EXPORT_VERSION=0x600`. The incremental image reuses configured build metadata, so identify it by its SHA-256.

~~~bash
source env.sh
bash tools/verify-patch-replay.sh 01b06b217415d4a7148166167f19f6d786f297a5
cmake --build build-amd64 --target win32k user32 powrprof --parallel 6
bash tests/build-api-live.sh
bash tests/fixtures/phase3s/build.sh
cc -std=c99 -Wall -Wextra -Werror -I source/sdk/include/reactos \
  tests/fixtures/phase3r/profile-parser.c -o "$(cat lab/latest-regression3s-dir)/profile-parser"
"$(cat lab/latest-regression3s-dir)/profile-parser"
~~~

The tested local image is `lab/api-live-YMD2gyzO/phoenix-api-live.iso`, SHA-256 `315638ab55c3df8e28e97b8f233639abfa3c55f972b56ee059e6bb3e294b0058`. Use the [guest procedure](../tests/README.md#phase-3s-window-notifications-and-snap-state) with a fresh copy of the fixture. The ISO, driver binaries and raw serial logs stay local.

## Rollback

Stop the disposable guest and discard its test media. Boot the preserved 3R LiveCD with SHA-256 `059ec5748ba7bf0ada86757dbc3b68bb8a8dfef03505cefb2e9046171de4969a` or reconstruct the [3R source](phase3r.md) with patches 0001 through 0019 in a separate checkout. Keep USER32 and win32k from the same build. The existing installation and recovery snapshot need no changes.

## Proposed Phase 3T

Trace input enumeration from the native device inventory to USER32. Start with tests for real device identity, buffer sizing, and removal. Leave display-affinity protection disabled until actual capture behavior can be demonstrated.
