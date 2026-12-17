# Phoenix ReactOS: eventual bare-metal target
Recorded 2026-12-17 from the user's chosen target.

## Dell Precision 7730
- Intel Core i7-8750H (6 cores / 12 threads, x86-64).
- 16 GB RAM and 512 GB NVMe SSD per the referenced listing.
- Dell's platform specifications list Intel CM246, multiple storage options,
  integrated or optional discrete graphics, and multiple wireless options.
  Specific GPU, storage controller, Wi-Fi, Ethernet, USB and firmware versions
  must be established from the actual unit, not inferred from its model name.

Reference: https://www.ebay.com/itm/147623992587
Dell documentation: https://www.dell.com/support/home/en-us/product-support/product/precision-17-7730-laptop/docs

## Read-only inventory when the hardware is available
From a Linux live USB or existing Linux installation:
- `lscpu` (CPU features, core count).
- `lspci -nn` (PCI device IDs and controllers).
- `lsusb` (USB controllers/devices).
- `lsblk -o NAME,SIZE,MODEL,TRAN` (storage type and capacity; no unique serial numbers).
- `test -d /sys/firmware/efi && echo UEFI || echo Legacy`.
Do not collect service tags, serial numbers, MAC addresses or personal files.

## Hardware enablement gates
1. VM boot and native AMD64 API regression tests; virtual UEFI/ACPI, SMP
   and NVMe device tests in a disposable VM before physical testing.
2. Establish whether the actual laptop supports the required firmware boot
   path; read-only inventory first. No firmware setting changes yet.
3. USB xHCI input and boot media; ACPI interrupt routing and CPU topology.
4. Storage controller/NVMe read-only detection, then isolated spare/build-test
   media with a backup. Do not install onto the existing laptop SSD.
5. Basic display, Ethernet, audio, battery/power/thermal management; validate
   each subsystem independently.
6. Wi-Fi and accelerated graphics only after hardware IDs are known and an
   appropriate driver strategy is selected.

No physical deployment, firmware flash, partition changes, passthrough, or
host hardware changes authorized by this roadmap. The existing VM is the
development sandbox. Current Phoenix userspace compatibility is separate
from physical device-driver readiness.
