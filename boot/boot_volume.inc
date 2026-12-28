; ================================================================
; The boot disk's FAT12 volume: /bin with the programs, and /efi with
; what a UEFI PC starts. The rest is free for the user's files.
;
; The build defines <NAME>_BYTES with the size of each program, the
; kernel and the UEFI loader.
; ================================================================

; The 64-bit image has no programs yet, and an empty /bin.
%ifndef KERNEL64
%ifndef MENU_BYTES
%error "program sizes must be defined by the build"
%endif
%endif

%define CLUSTER_SECTORS 2
%define CLUSTER_BYTES   (CLUSTER_SECTORS * 512)
%define FAT_SECTORS     3
%define ROOT_ENTRIES    224
%define EOC             0xFFF

%define ATTR_FILE       0x20
%define ATTR_LABEL      0x08
%define ATTR_DIRECTORY  0x10
%define LOWER_NAME      0x18

%define clusters_of(bytes) (((bytes) + CLUSTER_BYTES - 1) / CLUSTER_BYTES)

; The kernel is the first file: the UEFI loader (uefi.asm) reads it
; from the first data sector. /bin and the programs follow it.
%define KERNEL_CLUSTER 2
%define BIN_CLUSTER   (KERNEL_CLUSTER + clusters_of(KERNEL_BYTES))
%define MENU_CLUSTER  (BIN_CLUSTER + 1)
%define SH_CLUSTER    (MENU_CLUSTER + clusters_of(MENU_BYTES))
%define EDIT_CLUSTER  (SH_CLUSTER + clusters_of(SH_BYTES))
%define HELLO_CLUSTER (EDIT_CLUSTER + clusters_of(EDIT_BYTES))
%define DISPLAY_CLUSTER (HELLO_CLUSTER + clusters_of(HELLO_BYTES))

%ifdef KERNEL64
%define EFI_CLUSTER   (BIN_CLUSTER + 1)
%else
%define EFI_CLUSTER   (DISPLAY_CLUSTER + clusters_of(DISPLAY_BYTES))
%endif
%define EFIBOOT_CLUSTER (EFI_CLUSTER + 1)
%define MYOS_CLUSTER  (EFI_CLUSTER + 2)
%define LOADER_CLUSTER (EFI_CLUSTER + 3)

; short_entry "NAME    EXT", attributes, cluster, size [, case flags]
%macro short_entry 4-5 0
    db %1
    db %2, %5
    times 13 db 0
    dw %3
    dd %4
%endmacro

; ---- allocation table: one value per cluster --------------------
%assign fat_entries 0

%macro fat_value 1
    %assign fat_%[fat_entries] %1
    %assign fat_entries fat_entries + 1
%endmacro

; chain first_cluster, bytes
%macro chain 2
    %assign %%next %1 + 1
    %rep clusters_of(%2) - 1
        fat_value %%next
        %assign %%next %%next + 1
    %endrep
    fat_value EOC
%endmacro

    fat_value 0xFF8                      ; reserved
    fat_value EOC
    chain KERNEL_CLUSTER, KERNEL_BYTES
    fat_value EOC                        ; /bin
%ifndef KERNEL64
    chain MENU_CLUSTER, MENU_BYTES
    chain SH_CLUSTER, SH_BYTES
    chain EDIT_CLUSTER, EDIT_BYTES
    chain HELLO_CLUSTER, HELLO_BYTES
    chain DISPLAY_CLUSTER, DISPLAY_BYTES
%endif
    fat_value EOC                        ; /efi
    fat_value EOC                        ; /efi/boot
    fat_value EOC                        ; /efi/myos
    chain LOADER_CLUSTER, LOADER_BYTES
    %if fat_entries % 2
        fat_value 0
    %endif

; Two 12-bit entries in three bytes.
%macro fat_table 0
%%start:
    %assign %%i 0
    %rep fat_entries / 2
        %assign %%j %%i + 1
        %assign %%a fat_%[%%i]
        %assign %%b fat_%[%%j]
        db %%a & 0xFF, ((%%a >> 8) & 0x0F) | ((%%b & 0x0F) << 4), %%b >> 4
        %assign %%i %%i + 2
    %endrep
    times FAT_SECTORS * 512 - ($ - %%start) db 0
%endmacro

; ---- boot sector of the volume ----------------------------------
boot_volume:
    db 0xEB, 0x3C, 0x90
    db "MYOS    "
    dw 512
    db CLUSTER_SECTORS
    dw 1                                 ; reserved sectors
    db 2                                 ; FATs
    dw ROOT_ENTRIES
    dw BOOT_VOLUME_SECTORS
    db 0xF8
    dw FAT_SECTORS
    dw 32, 2                             ; CHS geometry, unused
    dd BOOT_VOLUME_START, 0
    db 0x80, 0, 0x29
    dd 0x4D594F53
    db "MYOS       "
    db "FAT12   "
    times 510 - ($ - boot_volume) db 0
    db 0x55, 0xAA

    fat_table
    fat_table

; ---- root directory ---------------------------------------------
boot_root:
    short_entry "MYOS       ", ATTR_LABEL, 0, 0
    short_entry "BIN        ", ATTR_DIRECTORY, BIN_CLUSTER, 0, LOWER_NAME
    short_entry "EFI        ", ATTR_DIRECTORY, EFI_CLUSTER, 0, LOWER_NAME
    times ROOT_ENTRIES * 32 - ($ - boot_root) db 0

; ---- clusters, from number 2 ------------------------------------
boot_data:
    incbin "kernel.bin"
    times (BIN_CLUSTER - 2) * CLUSTER_BYTES - ($ - boot_data) db 0
bin_directory:
    short_entry ".          ", ATTR_DIRECTORY, BIN_CLUSTER, 0
    short_entry "..         ", ATTR_DIRECTORY, 0, 0
%ifndef KERNEL64
    short_entry "MENU    ELF", ATTR_FILE, MENU_CLUSTER, MENU_BYTES, LOWER_NAME
    short_entry "SH      ELF", ATTR_FILE, SH_CLUSTER, SH_BYTES, LOWER_NAME
    short_entry "EDIT    ELF", ATTR_FILE, EDIT_CLUSTER, EDIT_BYTES, LOWER_NAME
    short_entry "HELLO   ELF", ATTR_FILE, HELLO_CLUSTER, HELLO_BYTES, LOWER_NAME
    short_entry "DISPLAY ELF", ATTR_FILE, DISPLAY_CLUSTER, DISPLAY_BYTES, LOWER_NAME
%endif
    times CLUSTER_BYTES - ($ - bin_directory) db 0

; program "file", first_cluster
%macro program 2
    times (%2 - 2) * CLUSTER_BYTES - ($ - boot_data) db 0
    incbin %1
%endmacro

%ifndef KERNEL64
    program "menu.elf", MENU_CLUSTER
    program "sh.elf", SH_CLUSTER
    program "edit.elf", EDIT_CLUSTER
    program "hello.elf", HELLO_CLUSTER
    program "display.elf", DISPLAY_CLUSTER
%endif

%macro directory 3                       ; cluster, parent, entry
    times (%1 - 2) * CLUSTER_BYTES - ($ - boot_data) db 0
    short_entry ".          ", ATTR_DIRECTORY, %1, 0
    short_entry "..         ", ATTR_DIRECTORY, %2, 0
    %3
%endmacro

    directory EFI_CLUSTER, 0, {short_entry "BOOT       ", ATTR_DIRECTORY, EFIBOOT_CLUSTER, 0, LOWER_NAME}
    short_entry "MYOS       ", ATTR_DIRECTORY, MYOS_CLUSTER, 0, LOWER_NAME
    directory EFIBOOT_CLUSTER, EFI_CLUSTER, {short_entry "BOOTX64 EFI", ATTR_FILE, LOADER_CLUSTER, LOADER_BYTES}
    directory MYOS_CLUSTER, EFI_CLUSTER, {short_entry "KERNEL  BIN", ATTR_FILE, KERNEL_CLUSTER, KERNEL_BYTES, LOWER_NAME}

    program "BOOTX64.EFI", LOADER_CLUSTER
