%ifndef LAYOUT_INC
%define LAYOUT_INC

; ================================================================
; Layout of the boot disk (os.bin), in 512-byte sectors.
;
; Boot sector and stage 2 come first. A FAT12 volume follows, listed in
; the boot sector's partition table: the kernels are in its reserved
; sectors, then come the programs.
; ================================================================

%define BOOT_IMAGE_SECTORS 2880          ; 1.44 MiB
%define BOOT_VOLUME_START  1024
%define BOOT_VOLUME_SECTORS (BOOT_IMAGE_SECTORS - BOOT_VOLUME_START)

%endif
