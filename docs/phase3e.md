# Phase 3E: genuine AMD64 private memory discard and virtual hardware gate
Date: 2026-12-17
Source parent: efebf1c1303e810d64b4a46aa6898df880acdb93 (Phase 3D)
Source commit: bf763cb6b56a3fba109200dd9eaeab4ca1136763
Patch: patches/0006-amd64-discard-virtual-memory.patch

## Implementation
- Added Phoenix private native NtDiscardVirtualMemory/ZwDiscardVirtualMemory
  (not a claim of Windows native syscall ABI or numbering), exposed public
  DiscardVirtualMemory through kernel32 on the AMD64 NT6-export build.
- Validate page alignment, nonzero size, overflow/user range, VAD type,
  private commitment, RW protection, present/implicit/explicit demand-zero
  state, PFN references/ownership and pin state under address-space,
  exclusive working-set and PFN locks.
- Preflight the complete range before changing any PTE. A valid private PTE
  becomes an invalid, nonzero committed RW demand-zero PTE. Invalidate its
  TLB entry before decrementing the page table and backing page PFN shares;
  mark backing PFN deleted so its last reference returns it to the free
  list. Leave VAD and process commit charges and used-entry counts unchanged.
- Untouched committed pages need no change. Subsequent access faults in new
  backing. This implementation produces demand-zero pages; applications
  must not rely on discarded contents.
- Native function returns NTSTATUS; Win32 wrapper returns a Win32 error code
  directly (rather than a boolean or LastError).

## Scope and constraints
AMD64, one active CPU only, at most 64 MiB per call, one ordinary private VAD,
committed PAGE_READWRITE pages, no pinned/locked, mapped/section, large
pages, transition/paged out leaves or nonresident page tables.
Failures reject without intentionally modifying the allocation. Restrict to
UP because current AMD64 TLB invalidation lacks the tested cross-CPU shootdown
needed before freeing a frame. This is a scoped implementation, not full
Windows behavior across all supported memory types. No pretend MEM_RESET
success or security-mitigation stubs.
Reference contract:
https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-discardvirtualmemory

## Build and static audit
Kernel, ntdll and kernel32 rebuilt with existing project-local GCC 13.0 / CMake
build. Kept original bootcd.iso and installed snapshot untouched.
Independent test ISO: lab/api-live-aaTOabwm/phoenix-api-live.iso
SHA-256: 34610946e4ef24c46ecbdd4c7f13a2c8fb9e7a8045020cb8e83540c6469a730d
New kernel32 export: DiscardVirtualMemory. New ntdll names:
NtDiscardVirtualMemory, ZwDiscardVirtualMemory.
Existing 1275 kernel32 and 1818 ntdll named exports retain ordinals.
Brave v1.101.63 three-file static AMD64 immediate missing pairs:
33 baseline -> 22 -> 18 -> 16 -> 15 -> 14.
Normal unresolved import refs 23 -> 21; present OS DLL missing normal+delay
exports 52 -> 50. API-set unresolved refs 30; missing DLL refs 30; unchanged.
No Brave runtime launch claim.

## Runtime
Disposable BIOS i440fx/KVM LiveCD, one configured CPU, 2 GiB RAM, NIC none,
no data/installed disk; regression floppy only.
- Phase 3E: 40/40 PASS. Real nonresidency confirmed via K32QueryWorkingSetEx;
  refault/read/write/release, untouched and partial-commit pages, locked and
  mixed read-only ranges rejected atomically, shared views rejected, repeated
  cycles, 6 MiB cross-page-table allocation fully discarded and refaulted.
- Phase 3A: 24/24; 3B: 26/26; 3C: 38/38; 3D: 15/15.
- Total 143/143 passing targeted regression checks, zero failures or skips.
- Original ISO checksum verified and phase1-installed QCOW2 snapshot listed.

## Virtual hardware gate
Separate OVMF UEFI/Q35 KVM guest with same read-only live ISO, 2 configured
vCPUs, 2 GiB RAM, no NIC, dummy 512 MiB QCOW2 NVMe device, emulated xHCI
controller/USB HID. OVMF VARS copied inside project; CODE read-only.
FreeLdr UEFI entry point logged, kernel booted, GUI wizard displayed, desktop
reached after USB HID devices detached from the isolated VM so PS/2 input
could operate. Confirmed NUMBER_OF_PROCESSORS=1 in guest command prompt.
This verifies virtual UEFI boot, NOT Dell bare-metal support. Firmware ACPI
enumerated 2 processors, HAL reports APIC UP DBG; no SMP execution. NVMe
PCI 1b36:0010 visible to PnP but InstallDevice failed. xHCI PCI 1b36:000d
was probed; HCSPARAMS1 read zero, capability validation and initialization
failed and driver unloaded. No claim USB HID or NVMe storage worked.
Filtered guest diagnostic evidence: tests/results/phase3e-uefi-hardware.txt.
Both disposable VMs stopped, no physical device or firmware touched.

## DLL search-policy audit (deferred to a dedicated phase)
SetDefaultDllDirectories is an application security-sensitive API. Merely
adding a successful kernel32 export or excluding current directory from one
search function is insufficient.
- dll/win32/kernel32/client/loader.c LoadLibraryExW creates its path with
  BaseComputeProcessDllPath; existing flags principally recognize
  LOAD_WITH_ALTERED_SEARCH_PATH, and modern LOAD_LIBRARY_SEARCH flags are
  not actually applied.
- dll/win32/kernel32/client/path.c BaseComputeProcessDllPath mixes application,
  current directory, default OS folders and PATH; SetDllDirectory state is
  held under BaseDllDirectoryLock.
- dll/ntdll/ldr/ldrutils.c LdrpResolveDllName and LdrpCheckForLoadedDll
  fall back to LdrpDefaultPath if a search path was not passed. sdk/lib/rtl/path.c
  RtlDosSearchPath_U treats an empty search string as current-directory
  lookup, so empty restricted user-directory policy must explicitly fail
  closed for relative names.
- dll/ntdll/ldr/ldrpe.c LdrpSnapThunk loads forwarder DLLs with NULL search path.
  Ordinary import walking threads a supplied DllPath through dependencies.
  A top-level-only kernel32 change would leave a bypass via forwarders.
- Need coherent process defaults across native and Win32 loader entry points,
  explicit per-load flags including dependency-only DLL_LOAD_DIR and absolute
  path requirements, SetDllDirectory and eventually Add/RemoveDllDirectory,
  immutable snapshots/lock-order safety with nested loads, and fail-closed
  empty directory handling without altering normal legacy search behavior.
- Test real tiny native x64 DLLs from isolated guest app/current/PATH/user
  locations, same basename chosen by documented precedence, explicit override,
  full absolute paths/dependencies/forwarders, invalid flags and concurrent
  updates. Verify no unintended load from current directory or PATH.
  Deliberately do not export SetDefaultDllDirectories until it is functional.
References:
https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-setdefaultdlldirectories
https://learn.microsoft.com/en-us/windows/win32/dlls/dynamic-link-library-search-order

## Next proposed phase
Phase 3F: actual restricted DLL loader policy with dependency and forwarder
coverage, plus isolated xHCI/NVMe and SMP investigation as separate gates.
