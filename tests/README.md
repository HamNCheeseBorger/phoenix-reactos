# Offline API probe

`api-probe.c` imports only older Windows APIs from kernel32 and msvcrt. It dynamically loads six system DLLs and checks named exports; missing functions are not called. The selected smoke tests use the guest's own libraries.

Run from the project root on the original Linux host:

```bash
bash tests/build-probe.sh
```

Requires the project-local MinGW toolchain, xorriso, mtools, and the regular host utilities. The script produces a new uniquely named output directory and a FAT12 floppy image containing PHXPROBE.EXE. The CD ISO is retained as a diagnostic artifact but **do not hot-swap it into this baseline guest**: a CDFS crash was observed. See [Phase 2 notes](../docs/phase2.md).

In the isolated VM attach the generated FAT12 image as a virtual floppy drive. Click Start → Run and run:

```text
cmd /k a:\phxprobe.exe a:\phxapi.txt
```

Wait for COMPLETE and the command prompt. Eject the floppy (ensure guest writes have finished) before accessing the image on the host. Retrieve the report with `mcopy -i /path/to/probe.img ::PHXAPI.TXT results.txt`. A return code of 1 means one or more basic behavior tests failed; 2 means report creation failed. Never read or modify a writable mounted image simultaneously from the host.

Baseline report: [phase2-amd64-baseline.txt](results/phase2-amd64-baseline.txt).

## Phase 3 native AMD64 behavior tests

| Source | Guest report | Expected checks at the 3R checkpoint |
|---|---|---:|
| [phase3a-regression.c](phase3a-regression.c) | PHX3A.TXT | 24 |
| [phase3b-regression.c](phase3b-regression.c) | PHX3B.TXT | 26 |
| [phase3c-regression.c](phase3c-regression.c) | PHX3C.TXT | 38 |
| [phase3d-regression.c](phase3d-regression.c) | PHX3D.TXT | 15 |
| [phase3e-regression.c](phase3e-regression.c) | PHX3E.TXT | 40 |
| [phase3f-regression.c](phase3f-regression.c) | PHX3F.TXT | 53 |
| [phase3g-regression.c](phase3g-regression.c) | PHX3G.TXT | 68 |
| [phase3h-regression.c](phase3h-regression.c) | PHX3H.TXT | 89 |
| [phase3i-regression.c](phase3i-regression.c) | PHX3I.TXT | 40 |
| [phase3j-regression.c](phase3j-regression.c) | PHX3J.TXT | 46 |
| [phase3k-regression.c](phase3k-regression.c) | PHX3K.TXT | 49 |
| [phase3l-regression.c](phase3l-regression.c) | PHX3L.TXT | 57 |
| [phase3m-regression.c](phase3m-regression.c) | PHX3M.TXT | 42 |
| [phase3n-regression.c](phase3n-regression.c) | PHX3N.TXT | 65 |
| [phase3o-regression.c](phase3o-regression.c) | PHX3O.TXT | 71 |
| [phase3p-regression.c](phase3p-regression.c) | PHX3P.TXT | 96 |
| [phase3q-regression.c](phase3q-regression.c) | PHX3Q.TXT | 86 |
| [phase3r-regression.c](phase3r-regression.c) | PHX3R.TXT | 80 |

The later suites are separate native PE32+ programs. Compile older suites using the project-local `x86_64-w64-mingw32-gcc -O2 -Wall -static` convention and put them on a freshly created FAT12 test floppy. For example, from the harness root:

```bash
source env.sh
out=$(mktemp -d "$PWD/lab/regression-3a-e-XXXXXXXX")
for phase in a b c d e; do
  x86_64-w64-mingw32-gcc -O2 -Wall -static -o "$out/PHX3${phase^^}.EXE" "tests/phase3$phase-regression.c"
done
mformat -C -i "$out/regression.img" -f 1440 ::
for exe in "$out"/*.EXE; do mcopy -i "$out/regression.img" "$exe" "::$(basename "$exe")"; done
```

The combined-floppy method was used in the local Phase 3E/3F lab. Check that today's compiler outputs fit; if not, use separate floppy images. For 3F use `bash tests/fixtures/phase3f/build.sh` instead so the test app and distinguishing native DLLs have the intended directory layout.

Boot the staged candidate ISO in a disposable diskless, network-disconnected QEMU guest with the chosen test floppy mounted as drive A at startup. In a guest command prompt run the programs with output paths:

```text
a:\phx3a.exe a:\phx3a.txt
a:\phx3b.exe a:\phx3b.txt
a:\phx3c.exe a:\phx3c.txt
a:\phx3d.exe a:\phx3d.txt
a:\phx3e.exe a:\phx3e.txt
```

For 3F, reboot with its own test floppy as primary drive A and run:

```text
a:\app\phx3f.exe a:\phx3f.txt
```

Wait for each SUMMARY and COMPLETE line. Eject test media or stop the VM before extracting reports with mcopy. Check the guest-written reports for PASS/FAIL/SKIP (do not infer results from a successful process start). During 3F, a second/hot-swapped floppy was not recognized; attach the required media at boot instead. No CD hot-swap. Do not read/write mounted writable images from the host. Results: [earlier suite reruns](results/phase3f-earlier-regression.txt) and [3F](results/phase3f-regression.txt). For full reproducibility, record the exact candidate ISO hash, VM configuration, toolchain, report files and any deviations.

## Phase 3G: priorities and NX diagnostic

From harness root, run `bash tests/fixtures/phase3g/build.sh` to compile both native test executables and create deterministic file-mapping fixtures on a uniquely named FAT12 image. Attach the image as drive A at guest boot. After desktop:

```text
cmd /k a:\phx3g.exe a:\phx3g.txt
a:\phxnx.exe a:\phxnx.txt
```

Run the NX diagnostic only after the core test completes; it executes sacrificial child processes and is not part of the regression count. Wait for COMPLETE and eject / quit before extracting both reports. Preserve capped `PHX page-priority:` lines from the serial log to verify actual allocation ordering. See [3G report](../docs/phase3g.md) for expected outcomes, scope and initial failures. [All 3A–3F reruns](results/phase3g-earlier-regression.txt), [3G](results/phase3g-regression.txt), [NX](results/phase3g-nx-probe.txt).

## Phase 3H: package identity and deployment query behavior

Run `bash tests/fixtures/phase3h/build.sh` from the harness root. The script compiles the native AMD64 test and creates a fresh FAT12 image. Boot the candidate ISO in a disposable isolated guest with this image as drive A, then run:

```text
cmd /k a:\phx3h.exe a:\phx3h.txt
```

Wait for SUMMARY and COMPLETE, eject/stop and use mcopy to extract PHX3H.TXT. Test grammar, exact byte/character sizing, buffer canaries, current unpackaged process, empty enumeration, missing package path and page-boundary/inaccessible input. Results: [89 new](results/phase3h-regression.txt), [264 prior reruns](results/phase3h-earlier-regression.txt), [NX rerun](results/phase3h-nx-rerun.txt), [export comparison](results/phase3h-export-comparison.txt). No AppX package installation or real-browser use is tested. [Phase report](../docs/phase3h.md).

## Phase 3I: extended Winsock resolver lifecycle

Run `bash tests/fixtures/phase3i/build.sh`; explicitly rebuild ws2_32 before staging the LiveCD. Attach the generated floppy at boot of an isolated diskless VM with `-nic none`. Run:

```text
cmd /k a:\phx3i.exe a:\phx3i.txt
```

Wait for COMPLETE, eject/quit the guest and extract PHX3I.TXT. The native AMD64 fixture checks six symbols, IPv4/IPv6/local results, event/callback completion, deadline and cancellation races, stale tokens and copied inputs. It does not perform external DNS. [40 new](results/phase3i-regression.txt), [353 earlier](results/phase3i-earlier-regression.txt), [NX rerun](results/phase3i-nx-rerun.txt), [export comparison](results/phase3i-export-comparison.txt), [phase report](../docs/phase3i.md).


## Phase 3J: kernel-owned power request lifecycle

Run `bash tests/fixtures/phase3j/build.sh`. Explicitly rebuild kernel32 and ntoskrnl before staging the uniquely named LiveCD. Boot an isolated diskless, network-disabled guest with the floppy and run:

    cmd /k a:\phx3j.exe a:\phx3j.txt

Wait for COMPLETE and the command prompt; quit or eject before extracting PHX3J.TXT. Native AMD64 test covers captured simple reason, independent objects, typed and restricted handles, reference counts, concurrency and process-exit cleanup. The private Phoenix query info levels are not the Windows native ABI; no hardware suspend/resume, monitor power-off or policy inhibition is exercised. [46 new](results/phase3j-regression.txt), [393 earlier](results/phase3j-earlier-regression.txt), [NX rerun](results/phase3j-nx-rerun.txt), [export comparison](results/phase3j-export-comparison.txt), [phase report](../docs/phase3j.md).


## Phase 3K: native mapped-data section-cache prefetch

Run `bash tests/fixtures/phase3k/build.sh` to generate a fresh deterministic FAT12 fixture with 192 KiB of file data. Explicitly rebuild ntoskrnl, ntdll and kernel32 before staging the uniquely named LiveCD. Boot an isolated diskless, network-disabled guest with the floppy and run:

    cmd /k a:\phx3k.exe a:\phx3k.txt

Wait for the command prompt and stop/eject before extracting PHX3K.TXT. The new fixture exercises cold file-backed cache fill, warm repeats, nonzero view offsets, cross-process access, negative validation and working-set noninsertion. Extract bounded PHX prefetch serial lines to independently observe actual cached section pages before and after the call. No physical speedup, image/private/pagefile prefetch, SMP or all Windows behavior is claimed. [49 new](results/phase3k-regression.txt), [kernel cache evidence](results/phase3k-section-cache-evidence.txt), [439 earlier](results/phase3k-earlier-regression.txt), [NX rerun](results/phase3k-nx-rerun.txt), [export comparison](results/phase3k-export-comparison.txt), [phase report](../docs/phase3k.md).

## Phase 3L: enforced native AMD64 mitigation subset

Run `bash tests/fixtures/phase3l/build.sh`. Explicitly rebuild ntoskrnl, ntdll and kernel32 and stage a new LiveCD. Boot an isolated diskless, offline guest with the generated floppy:

```text
cmd /k a:\phx3l.exe a:\phx3l.txt
```

The fixture enables the irreversible Win32k restriction only in a disposable child, initializes USER32 for the raw baseline syscall, checks actual denial and continued non-GUI service, independent process state, a newly created thread, permission and malformed-buffer paths. Do not set the restriction in the shell or the LiveCD desktop. Wait for the prompt, stop the VM, extract PHX3L.TXT. Results: [57 new](results/phase3l-regression.txt), [488 former](results/phase3l-earlier-regression.txt), [NX rerun](results/phase3l-nx-rerun.txt), [stub and denial target](results/phase3l-win32k-stub.txt), [export comparison](results/phase3l-export-comparison.txt), [phase report](../docs/phase3l.md). No other mitigation policy or browser security is claimed.

## Phase 3M: bounded real local runtime exception callback lifecycle

Run `bash tests/fixtures/phase3m/build.sh`. Explicitly build kernel32 and phxwer before staging the LiveCD. Boot disposable offline, diskless guest with fixture floppy and run:

```text
cmd /k a:\phx3m.exe a:\phx3m.txt
```

The CRT-free synthetic child intentionally crashes; the DLL writes synthetic markers to the floppy. The guest test temporarily changes only the fixture allowlist value. Do not test on the recovery system or physical hardware. Wait for the prompt, stop guest, extract PHX3M.TXT. [Results](results/phase3m-regression.txt) (42 checks), [545 earlier](results/phase3m-earlier-regression.txt), [NX](results/phase3m-nx-rerun.txt), [dispatch evidence](results/phase3m-dispatch-evidence.txt), [phase notes](../docs/phase3m.md). No claim of full Windows Error Reporting, browser launch or sandbox readiness.

## Phase 3N: native API-set aliases and real process-local wait/wake

Run bash tests/fixtures/phase3n/build.sh. Explicitly build ntdll, ntdll_vista and kernel32 before staging the LiveCD. Boot a disposable offline diskless guest with the generated fixture floppy. Run:

~~~text
cmd /k a:\phx3n.exe a:\phx3n.txt
~~~

The synthetic fixture links real static imports and contains a forwarding DLL and harmless shadow DLLs; no browser binary is needed. Wait for the prompt, stop the guest and extract PHX3N.TXT. [65 new](results/phase3n-regression.txt), [587 earlier](results/phase3n-earlier-regression.txt), [NX](results/phase3n-nx-rerun.txt), [failed initial run](results/phase3n-preliminary-regression.txt), [focused loader evidence](results/phase3n-loader-evidence.txt), [phase notes](../docs/phase3n.md). The actual queue and host resolution are verified only for the tested subset. No full API-set/WinRT or browser readiness claim.

## Phase 3O: precise active-state interrupt time and real kernel-object identity

Run bash tests/fixtures/phase3o/build.sh. Explicitly build ntoskrnl, ntdll and kernel32 before staging an independent LiveCD with tests/build-api-live.sh. Boot a disposable offline diskless guest with the generated fixture floppy. Run:

~~~text
cmd /k a:\phx3o.exe a:\phx3o.txt
~~~

Wait for the prompt, stop the guest and extract PHX3O.TXT. [71 new](results/phase3o-regression.txt), [652 earlier](results/phase3o-earlier-regression.txt), [NX](results/phase3o-nx-rerun.txt), [initial build failure and correction](results/phase3o-build-evidence.txt), [export/syscall evidence](results/phase3o-export-evidence.txt), [loader evidence](results/phase3o-loader-evidence.txt), [phase notes](../docs/phase3o.md). Native time, invalid buffer checks, object identity/refcounts, concurrency, static/dynamic/forwarding imports and poison bypass are tested. No suspend or SMP capability inferred.

## Phase 3P: real legacy-profile scheme reads

Run bash tests/fixtures/phase3p/build.sh. Explicitly build powrprof and ntdll before staging an independent LiveCD with tests/build-api-live.sh. Boot a disposable offline diskless guest with the generated floppy. This fixture creates and edits ephemeral registry profiles and reselects the active stored ID, then restores it; **never run it in a persistent guest or host**. Run:

~~~text
cmd /k a:\phx3p.exe a:\phx3p.txt
~~~

Wait for the prompt, stop the guest and extract PHX3P.TXT. [96 new](results/phase3p-regression.txt), [723 earlier](results/phase3p-earlier-regression.txt), [NX](results/phase3p-nx-rerun.txt), [initial failed guest](results/phase3p-preliminary-regression.txt), [build](results/phase3p-build-evidence.txt), [exports](results/phase3p-export-evidence.txt), [loader](results/phase3p-loader-evidence.txt), [phase report](../docs/phase3p.md). No actual device power state or Windows canonical scheme identity is established.

## Phase 3Q: native system DPI and process registration

Run bash tests/fixtures/phase3q/build.sh. Explicitly build win32k, user32, user32_vista, shcore and ntdll before staging a new LiveCD with tests/build-api-live.sh. Boot an offline, diskless disposable guest with the generated fixture floppy. Run:

~~~text
cmd /k a:\phx3q.exe a:\phx3q.txt
~~~

Wait for the prompt, stop guest and extract PHX3Q.TXT. [86 new](results/phase3q-regression.txt), [819 earlier](results/phase3q-earlier-regression.txt), [NX](results/phase3q-nx-rerun.txt), [build](results/phase3q-build-evidence.txt), [exports](results/phase3q-export-evidence.txt), [loader](results/phase3q-loader-evidence.txt), [phase report](../docs/phase3q.md). The synthetic fixture measures GDI and API values, validates rejected buffers and modes, races process registration, and spawns independent child cases. Native 96-DPI single monitor verified, not per-monitor virtualization.

## Phase 3R power queries and platform roles

Follow the [build steps](../docs/phase3r.md#reproducing-the-checkpoint) before booting the image. The [fixture script](fixtures/phase3r/build.sh) runs 36 host checks on the production ACPI parser and role helper. It then creates a new FAT12 image with the AMD64 executable, static importer, forwarding DLL and a same-named shadow DLL. Use a fresh copy as drive A in an isolated LiveCD guest with no network or hard disk. The guest tests assume a battery-free i440fx BIOS VM, an ACPI FADT exposed in the hardware hive, and the default test account.

~~~text
cmd /k a:\phx3r.exe a:\phx3r.txt
~~~

After the command prompt returns, stop the guest and read `PHX3R.TXT` with mtools. The fixture changes privileges only in its own process, exercises restricted impersonation, and releases its counted power requests. Check for 80 passes, zero failures and a final `COMPLETE` marker. Rerun 3A through 3Q on the same ISO with their own clean media and run the NX diagnostic separately.

[Guest results](results/phase3r-regression.txt) · [Host parser and role tests](results/phase3r-parser.txt) · [Earlier suites](results/phase3r-earlier-regression.txt) · [NX diagnostics](results/phase3r-nx-rerun.txt) · [Phase report](../docs/phase3r.md)

## Phase 3S window notifications and snap state

Use only the disposable offline AMD64 LiveCD. The [fixture build](fixtures/phase3s/build.sh) compiles a kernel adapter and the [window test](phase3s-regression.c) into a separate FAT12 image. Never load the adapter on a physical host or in another OS. The [phase report](../docs/phase3s.md#reproducing-the-checkpoint) lists the build commands.

1. From the harness root, pass the relative path of the new image to `bash tools/qemu-power/launch.sh lab/api-live-XXXXXXXX/phoenix-api-live.iso`. Replace the directory with the one printed by the build. The launcher copies the pristine floppy and prints a private session directory. Keep QEMU open.
2. Choose LiveCD mode and wait for the desktop. Run the printed `python3 tools/qemu-power/controller.py lab/new3s-XXXXXXXX` command in another host terminal using the actual directory. It waits up to four minutes for COM1 to report that the driver is listening. Only one client should use QMP at a time.
3. In the guest Run dialog, enter `cmd /k a:\phx3s.exe a:\phx3s.txt`. Leave input alone during the Win+Left test. The guest creates and later deletes the demand-start service. The host uses a private emulated COM2 channel. Expect two QMP STOP and RESUME pairs, a driver unload marker and the guest prompt.
4. After the prompt returns, close the VM and wait for QEMU to exit. Only then run `mtype -i lab/new3s-XXXXXXXX/regression.img ::PHX3S.TXT` with the real session directory. Require 54 passes, zero failures and `COMPLETE`. A failed controller or aborted transition invalidates the run even if a report exists.

For the independent timing check, repeat with a fresh guest and append `--cycles 2` to the controller command. It waits five seconds before each preparation and two seconds before stopping the VM, regardless of the application. It checks the driver and QMP acknowledgments. Verify the guest report separately. Keep local sockets private and use a fresh directory per guest. Raw serial output stays local. A controller timeout requires inspecting the disposable VM before closing it.

[Guest report](results/phase3s-regression.txt) · [Controller evidence](results/phase3s-transitions.txt) · [Earlier suites](results/phase3s-earlier-regression.txt) · [Host parser](results/phase3s-parser.txt) · [NX diagnostics](results/phase3s-nx-rerun.txt)
