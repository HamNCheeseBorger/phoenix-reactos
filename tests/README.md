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
