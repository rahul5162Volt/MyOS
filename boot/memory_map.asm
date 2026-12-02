bits 16

; ================================================================
; BIOS E820 memory map
; ================================================================

memory_map_detect:
    xor ax, ax
    mov es, ax

    xor ebx, ebx
    mov di, MEMORY_MAP_ADDRESS
    mov word [MEMORY_MAP_COUNT_ADDRESS], 0

.next:
    ; Initialize extended attributes.
    mov dword [es:di + 20], 1

    mov eax, 0xE820
    mov edx, 0x534D4150
    mov ecx, 24
    int 0x15

    jc .done

    cmp eax, 0x534D4150
    jne .done

    ; BIOS must return at least the original 20-byte entry.
    cmp ecx, 20
    jb .done

    ; If a 24-byte entry was returned, check its validity bit.
    cmp ecx, 24
    jb .valid

    test dword [es:di + 20], 1
    jz .next_entry

.valid:
    inc word [MEMORY_MAP_COUNT_ADDRESS]
    add di, 24

    cmp word [MEMORY_MAP_COUNT_ADDRESS], MEMORY_MAP_MAX_ENTRIES
    jae .done

.next_entry:
    test ebx, ebx
    jnz .next

.done:
    ret