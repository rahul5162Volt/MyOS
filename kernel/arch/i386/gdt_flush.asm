bits 32

section .text

global gdt_flush
global tss_flush

; void gdt_flush(const gdt_pointer_t* pointer)
gdt_flush:
    mov eax, [esp + 4]
    lgdt [eax]

    mov ax, 0x10            ; kernel data selector
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax

    jmp 0x08:.reload_cs     ; far jump reloads CS with kernel code

.reload_cs:
    ret

; void tss_flush(uint16_t selector)
tss_flush:
    mov ax, [esp + 4]
    ltr ax
    ret

section .note.GNU-stack noalloc noexec nowrite progbits
