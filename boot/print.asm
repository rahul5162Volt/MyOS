bits 16

; ================================================================
; Say why the boot stopped, then halt. SI = message, ending in 0.
; ================================================================

boot_fail:
    cld

.next:
    lodsb
    test al, al
    jz .hang

    mov ah, 0x0E
    xor bx, bx
    int 0x10
    jmp .next

.hang:
    cli
    hlt
    jmp .hang
