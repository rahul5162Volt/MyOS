%ifndef MEMORY_INC
%define MEMORY_INC

; ================================================================
; MyOS physical memory layout
; ================================================================

; Stage 2 bootloader
%define STAGE2_LOAD_ADDRESS       0x8000

; Kernel (loaded here; linked to run at 0xC0000000 + this address)
%define KERNEL_LOAD_ADDRESS       0x10000
%define KERNEL_LOAD_SEGMENT       0x1000

; The 64-bit kernel's second entry, for a loader already in long mode
; (keep in sync with kernel/arch/x86_64/kernel_entry.asm).
%define KERNEL_ENTRY64_OFFSET     8

; The kernel image and its .bss must end below this address
; (keep in sync with KERNEL_MEMORY_LIMIT in the linker.ld in kernel/arch).
%define KERNEL_MEMORY_LIMIT       0x80000
%define KERNEL_MAX_SECTORS        ((KERNEL_MEMORY_LIMIT - KERNEL_LOAD_ADDRESS) / 512)

; Video information passed from stage2 to the kernel
%define VIDEO_INFO_ADDRESS        0x9000

; The boot disk's volume, copied to RAM by stage2 (keep in sync with
; drivers/disk/boot_disk.h). The dword holds its size in sectors, 0 if
; the copy failed. The copy goes through the bounce buffer.
%define BOOT_VOLUME_INFO_ADDRESS  0x9010
%define BOOT_VOLUME_MEMORY        0x100000
; The ACPI root pointer's address, or 0 to search the BIOS areas, and
; which firmware booted (keep in sync with kernel/boot_info.h).
%define BOOT_RSDP_ADDRESS         0x9020
%define BOOT_FIRMWARE_ADDRESS     0x9024
%define BOOT_FIRMWARE_BIOS        0
%define BOOT_FIRMWARE_UEFI        1

%define BOUNCE_SEGMENT            0x8000

; Real-mode stack
%define REAL_MODE_STACK           0x7000

; Protected-mode kernel stack
%define PROTECTED_MODE_STACK      0x90000

%define BOOT_DRIVE_ADDRESS        0x7DF0

; BIOS E820 memory map
%define MEMORY_MAP_ADDRESS       0xA000
%define MEMORY_MAP_MAX_ENTRIES   32
%define MEMORY_MAP_COUNT_ADDRESS 0xAFF0

%endif