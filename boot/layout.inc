%ifndef LAYOUT_INC
%define LAYOUT_INC

; ================================================================
; Layout of the boot disk (os.bin), in 512-byte sectors.
;
; Boot sector, stage 2 and kernel come first. A FAT12 volume with the
; programs follows, listed in the boot sector's partition table.
; The kernel is at most 896 sectors, so it always ends before it.
; ================================================================

%define BOOT_IMAGE_SECTORS 2880          ; 1.44 MiB
%define BOOT_VOLUME_START  1024
%define BOOT_VOLUME_SECTORS (BOOT_IMAGE_SECTORS - BOOT_VOLUME_START)

%endif
