; ================================================================
; The boot disk's FAT12 volume: /bin with the programs. The rest of
; the volume is free for the user's files.
;
; The build defines <NAME>_BYTES with the size of each program.
; ================================================================

%ifndef MENU_BYTES
%error "program sizes must be defined by the build"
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

; /bin is cluster 2; the programs follow it.
%define BIN_CLUSTER   2
%define MENU_CLUSTER  3
%define SH_CLUSTER    (MENU_CLUSTER + clusters_of(MENU_BYTES))
%define EDIT_CLUSTER  (SH_CLUSTER + clusters_of(SH_BYTES))
%define HELLO_CLUSTER (EDIT_CLUSTER + clusters_of(EDIT_BYTES))
%define DISPLAY_CLUSTER (HELLO_CLUSTER + clusters_of(HELLO_BYTES))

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
    fat_value EOC                        ; /bin
    chain MENU_CLUSTER, MENU_BYTES
    chain SH_CLUSTER, SH_BYTES
    chain EDIT_CLUSTER, EDIT_BYTES
    chain HELLO_CLUSTER, HELLO_BYTES
    chain DISPLAY_CLUSTER, DISPLAY_BYTES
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
    times ROOT_ENTRIES * 32 - ($ - boot_root) db 0

; ---- clusters, from number 2 ------------------------------------
boot_data:
    short_entry ".          ", ATTR_DIRECTORY, BIN_CLUSTER, 0
    short_entry "..         ", ATTR_DIRECTORY, 0, 0
    short_entry "MENU    ELF", ATTR_FILE, MENU_CLUSTER, MENU_BYTES, LOWER_NAME
    short_entry "SH      ELF", ATTR_FILE, SH_CLUSTER, SH_BYTES, LOWER_NAME
    short_entry "EDIT    ELF", ATTR_FILE, EDIT_CLUSTER, EDIT_BYTES, LOWER_NAME
    short_entry "HELLO   ELF", ATTR_FILE, HELLO_CLUSTER, HELLO_BYTES, LOWER_NAME
    short_entry "DISPLAY ELF", ATTR_FILE, DISPLAY_CLUSTER, DISPLAY_BYTES, LOWER_NAME
    times CLUSTER_BYTES - ($ - boot_data) db 0

; program "file", first_cluster
%macro program 2
    times (%2 - 2) * CLUSTER_BYTES - ($ - boot_data) db 0
    incbin %1
%endmacro

    program "menu.elf", MENU_CLUSTER
    program "sh.elf", SH_CLUSTER
    program "edit.elf", EDIT_CLUSTER
    program "hello.elf", HELLO_CLUSTER
    program "display.elf", DISPLAY_CLUSTER
