; ================================================================
; Scratch disk for the disk and FAT tests: 4 MiB, attached as the
; second drive.
;
; The disk tests write only to a disk that starts with this text, so
; they can never touch a real one. They write below the partition and
; to the last sector.
;
; The partition at 1 MiB is a FAT12 volume with the files the FAT
; tests read. tools/make-fat-test-disk.sh fills the same files in with
; the usual Linux tools; keep the two in step.
; ================================================================

%define SECTOR          512
%define IMAGE_SECTORS   8192
%define PART_START      2048
%define PART_SECTORS    6000

%define CLUSTER_SECTORS 2
%define CLUSTER_BYTES   (CLUSTER_SECTORS * SECTOR)
%define FAT_COUNT       2
%define FAT_SECTORS     9
%define ROOT_ENTRIES    224
%define EOC             0xFFF

%define ATTR_FILE       0x20
%define ATTR_LABEL      0x08
%define ATTR_DIRECTORY  0x10
%define LOWER_NAME      0x18

; BIG.BIN is in two pieces, the second across a FAT sector boundary.
%define BIG_BYTES       20000
%define BIG_FIRST       10
%define BIG_SECOND      338
%define BIG_PIECE       10
%define MANY_FILES      40

; Programs from user/, padded to a fixed size so that their cluster
; chains don't depend on how big the compiler makes them.
%define BIN_CLUSTER     360
%define HELLO_CLUSTER   361
%define PROGRAM_CLUSTERS 32
%define LIBTEST_CLUSTER (HELLO_CLUSTER + PROGRAM_CLUSTERS)
%define SH_CLUSTER      (LIBTEST_CLUSTER + PROGRAM_CLUSTERS)
%define MENU_CLUSTER    (SH_CLUSTER + PROGRAM_CLUSTERS)
%define EDIT_CLUSTER    (MENU_CLUSTER + PROGRAM_CLUSTERS)
%define DISPLAY_CLUSTER (EDIT_CLUSTER + PROGRAM_CLUSTERS)
%define PROGRAM_BYTES   (PROGRAM_CLUSTERS * CLUSTER_BYTES)
; The last one carries the fonts and takes three slots.
%define DISPLAY_CLUSTERS (PROGRAM_CLUSTERS * 3)
%define DISPLAY_BYTES   (DISPLAY_CLUSTERS * CLUSTER_BYTES)
; The 64-bit build adds the 32-bit hello and libtest.
%define HELLO32_CLUSTER (DISPLAY_CLUSTER + DISPLAY_CLUSTERS)
%define LIBT32_CLUSTER  (HELLO32_CLUSTER + PROGRAM_CLUSTERS)

; short_entry "NAME    EXT", attributes, cluster, size [, case flags]
%macro short_entry 4-5 0
    db %1
    db %2, %5
    times 13 db 0
    dw %3
    dd %4
%endmacro

; One long-name entry: sequence byte, checksum, name, first character.
%macro long_part 4
    %strlen %%length %3
    db %1
    %assign %%i 0
    %rep 13
        %if %%i == 5
            db 0x0F, 0, %2
        %endif
        %if %%i == 11
            dw 0
        %endif
        %assign %%at %4 + %%i
        %if %%at < %%length
            %substr %%c %3 %%at + 1
            dw %%c
        %elif %%at == %%length
            dw 0
        %else
            dw 0xFFFF
        %endif
        %assign %%i %%i + 1
    %endrep
%endmacro

; long_entry "long name", "SHORT   NAM", attributes, cluster, size
%macro long_entry 5
    %assign %%sum 0
    %assign %%i 1
    %rep 11
        %substr %%c %2 %%i
        %assign %%sum (((%%sum & 1) << 7) + (%%sum >> 1) + %%c) & 0xFF
        %assign %%i %%i + 1
    %endrep
    %strlen %%length %1
    %assign %%parts (%%length + 12) / 13
    %assign %%part %%parts
    %rep %%parts
        %if %%part == %%parts
            long_part 0x40 | %%part, %%sum, %1, (%%part - 1) * 13
        %else
            long_part %%part, %%sum, %1, (%%part - 1) * 13
        %endif
        %assign %%part %%part - 1
    %endrep
    short_entry %2, %3, %4, %5
%endmacro

; Two 12-bit FAT entries in three bytes.
%macro fat_pair 2
    db (%1) & 0xFF, (((%1) >> 8) & 0x0F) | (((%2) & 0x0F) << 4), (%2) >> 4
%endmacro

%macro fat_table 0
%%start:
    fat_pair 0xFF8, EOC                  ; reserved
    fat_pair EOC, EOC                    ; 2 HELLO.TXT, 3 long name
    fat_pair EOC, EOC                    ; 4 docs, 5 notes
    fat_pair EOC, 8                      ; 6 deep.txt, 7-9 many
    fat_pair 9, EOC
    %assign %%c BIG_FIRST
    %rep BIG_PIECE / 2
        %if %%c + 2 == BIG_FIRST + BIG_PIECE
            fat_pair %%c + 1, BIG_SECOND
        %else
            fat_pair %%c + 1, %%c + 2
        %endif
        %assign %%c %%c + 2
    %endrep
    times (BIG_SECOND * 3 / 2) - ($ - %%start) db 0
    %assign %%c BIG_SECOND
    %rep BIG_PIECE / 2
        %if %%c + 2 == BIG_SECOND + BIG_PIECE
            fat_pair %%c + 1, EOC
        %else
            fat_pair %%c + 1, %%c + 2
        %endif
        %assign %%c %%c + 2
    %endrep
    times (BIN_CLUSTER * 3 / 2) - ($ - %%start) db 0
    fat_pair EOC, HELLO_CLUSTER + 1      ; bin, hello.elf
    %assign %%c HELLO_CLUSTER + 1
    %rep (PROGRAM_CLUSTERS - 2) / 2
        fat_pair %%c + 1, %%c + 2
        %assign %%c %%c + 2
    %endrep
    fat_pair EOC, LIBTEST_CLUSTER + 1    ; libtest.elf
    %assign %%c LIBTEST_CLUSTER + 1
    %rep (PROGRAM_CLUSTERS - 2) / 2
        fat_pair %%c + 1, %%c + 2
        %assign %%c %%c + 2
    %endrep
    fat_pair EOC, SH_CLUSTER + 1         ; sh.elf
    %assign %%c SH_CLUSTER + 1
    %rep (PROGRAM_CLUSTERS - 2) / 2
        fat_pair %%c + 1, %%c + 2
        %assign %%c %%c + 2
    %endrep
    fat_pair EOC, MENU_CLUSTER + 1       ; menu.elf
    %assign %%c MENU_CLUSTER + 1
    %rep (PROGRAM_CLUSTERS - 2) / 2
        fat_pair %%c + 1, %%c + 2
        %assign %%c %%c + 2
    %endrep
    fat_pair EOC, EDIT_CLUSTER + 1       ; edit.elf
    %assign %%c EDIT_CLUSTER + 1
    %rep (PROGRAM_CLUSTERS - 2) / 2
        fat_pair %%c + 1, %%c + 2
        %assign %%c %%c + 2
    %endrep
    fat_pair EOC, DISPLAY_CLUSTER + 1    ; display.elf
    %assign %%c DISPLAY_CLUSTER + 1
    %rep (DISPLAY_CLUSTERS - 2) / 2
        fat_pair %%c + 1, %%c + 2
        %assign %%c %%c + 2
    %endrep
%ifdef KERNEL64
    fat_pair EOC, HELLO32_CLUSTER + 1    ; hello32.elf
    %assign %%c HELLO32_CLUSTER + 1
    %rep (PROGRAM_CLUSTERS - 2) / 2
        fat_pair %%c + 1, %%c + 2
        %assign %%c %%c + 2
    %endrep
    fat_pair EOC, LIBT32_CLUSTER + 1     ; libt32.elf
    %assign %%c LIBT32_CLUSTER + 1
    %rep (PROGRAM_CLUSTERS - 2) / 2
        fat_pair %%c + 1, %%c + 2
        %assign %%c %%c + 2
    %endrep
%endif
    fat_pair EOC, 0
    times FAT_SECTORS * SECTOR - ($ - %%start) db 0
%endmacro

; ---- sector 0: the mark, and a partition table ------------------
disk_start:
    db "MYOS SCRATCH DISK"
    times 446 - ($ - disk_start) db 0
    db 0, 0, 0, 0                        ; not bootable, CHS unused
    db 0x01, 0, 0, 0                     ; FAT12
    dd PART_START, PART_SECTORS
    times 510 - ($ - disk_start) db 0
    db 0x55, 0xAA

    times PART_START * SECTOR - ($ - disk_start) db 0

; ---- boot sector of the volume ----------------------------------
volume_start:
    db 0xEB, 0x3C, 0x90
    db "MYOS    "
    dw SECTOR
    db CLUSTER_SECTORS
    dw 1                                 ; reserved sectors
    db FAT_COUNT
    dw ROOT_ENTRIES
    dw PART_SECTORS
    db 0xF8
    dw FAT_SECTORS
    dw 32, 2                             ; CHS geometry, unused
    dd PART_START, 0
    db 0x80, 0, 0x29
    dd 0x4D594F53
    db "MYOS TEST  "
    db "FAT12   "
    times 510 - ($ - volume_start) db 0
    db 0x55, 0xAA

    fat_table
    fat_table

; ---- root directory ---------------------------------------------
root_start:
    short_entry "MYOS TEST  ", ATTR_LABEL, 0, 0
    short_entry "HELLO   TXT", ATTR_FILE, 2, hello_end - hello
    short_entry {0xE5, "ELETED TXT"}, ATTR_FILE, 0, 0
    long_entry "A long file name.txt", "ALONGF~1TXT", ATTR_FILE, 3, long_end - long_text
    short_entry "EMPTY   TXT", ATTR_FILE, 0, 0, LOWER_NAME
    short_entry "DOCS       ", ATTR_DIRECTORY, 4, 0, LOWER_NAME
    short_entry "MANY       ", ATTR_DIRECTORY, 7, 0, LOWER_NAME
    short_entry "BIG     BIN", ATTR_FILE, BIG_FIRST, BIG_BYTES
    short_entry "BIN        ", ATTR_DIRECTORY, BIN_CLUSTER, 0, LOWER_NAME
    times ROOT_ENTRIES * 32 - ($ - root_start) db 0

; ---- clusters, from number 2 ------------------------------------
data_start:

%macro cluster 1
    times (%1 - 2) * CLUSTER_BYTES - ($ - data_start) db 0
%endmacro

    cluster 2
hello:
    db "Hello from FAT", 10
hello_end:

    cluster 3
long_text:
    db "A long name", 10
long_end:

    cluster 4
    short_entry ".          ", ATTR_DIRECTORY, 4, 0
    short_entry "..         ", ATTR_DIRECTORY, 0, 0
    short_entry "NOTES      ", ATTR_DIRECTORY, 5, 0, LOWER_NAME

    cluster 5
    short_entry ".          ", ATTR_DIRECTORY, 5, 0
    short_entry "..         ", ATTR_DIRECTORY, 4, 0
    short_entry "DEEP    TXT", ATTR_FILE, 6, deep_end - deep, LOWER_NAME

    cluster 6
deep:
    db "Deep down", 10
deep_end:

    cluster 7
    short_entry ".          ", ATTR_DIRECTORY, 7, 0
    short_entry "..         ", ATTR_DIRECTORY, 0, 0
%assign i 0
%rep MANY_FILES
    %assign tens i / 10
    %assign ones i % 10
    %defstr tens_text tens
    %defstr ones_text ones
    %strcat long_name "entry ", tens_text, ones_text, ".txt"
    %strcat short_name "ENTRY", tens_text, ones_text, " TXT"
    long_entry long_name, short_name, ATTR_FILE, 0, 0
    %assign i i + 1
%endrep

; BIG.BIN: each 32-bit word holds its own index.
    cluster BIG_FIRST
%assign word 0
%rep BIG_PIECE * CLUSTER_BYTES / 4
    dd word
    %assign word word + 1
%endrep

    cluster BIG_SECOND
%rep BIG_BYTES / 4 - word
    dd word
    %assign word word + 1
%endrep

    cluster BIN_CLUSTER
    short_entry ".          ", ATTR_DIRECTORY, BIN_CLUSTER, 0
    short_entry "..         ", ATTR_DIRECTORY, 0, 0
    short_entry "HELLO   ELF", ATTR_FILE, HELLO_CLUSTER, PROGRAM_BYTES, LOWER_NAME
    short_entry "LIBTEST ELF", ATTR_FILE, LIBTEST_CLUSTER, PROGRAM_BYTES, LOWER_NAME
    short_entry "SH      ELF", ATTR_FILE, SH_CLUSTER, PROGRAM_BYTES, LOWER_NAME
    short_entry "MENU    ELF", ATTR_FILE, MENU_CLUSTER, PROGRAM_BYTES, LOWER_NAME
    short_entry "EDIT    ELF", ATTR_FILE, EDIT_CLUSTER, PROGRAM_BYTES, LOWER_NAME
    short_entry "DISPLAY ELF", ATTR_FILE, DISPLAY_CLUSTER, DISPLAY_BYTES, LOWER_NAME
%ifdef KERNEL64
    short_entry "HELLO32 ELF", ATTR_FILE, HELLO32_CLUSTER, PROGRAM_BYTES, LOWER_NAME
    short_entry "LIBT32  ELF", ATTR_FILE, LIBT32_CLUSTER, PROGRAM_BYTES, LOWER_NAME
%endif

    cluster HELLO_CLUSTER
hello_program:
    incbin "hello.elf"
    times PROGRAM_BYTES - ($ - hello_program) db 0

    cluster LIBTEST_CLUSTER
libtest_program:
    incbin "libtest.elf"
    times PROGRAM_BYTES - ($ - libtest_program) db 0

    cluster SH_CLUSTER
sh_program:
    incbin "sh.elf"
    times PROGRAM_BYTES - ($ - sh_program) db 0

    cluster MENU_CLUSTER
menu_program:
    incbin "menu.elf"
    times PROGRAM_BYTES - ($ - menu_program) db 0

    cluster EDIT_CLUSTER
edit_program:
    incbin "edit.elf"
    times PROGRAM_BYTES - ($ - edit_program) db 0

    cluster DISPLAY_CLUSTER
display_program:
    incbin "display.elf"
    times DISPLAY_BYTES - ($ - display_program) db 0

%ifdef KERNEL64
    cluster HELLO32_CLUSTER
hello32_program:
    incbin "hello32.elf"
    times PROGRAM_BYTES - ($ - hello32_program) db 0

    cluster LIBT32_CLUSTER
libt32_program:
    incbin "libtest32.elf"
    times PROGRAM_BYTES - ($ - libt32_program) db 0
%endif

    times IMAGE_SECTORS * SECTOR - ($ - disk_start) db 0
