bits 32

global start
extern kernel_main
extern bss_start
extern kernel_end

; Placed in its own section so the linker script can keep it at 0x10000.
section .text.entry

start:
    mov esp, 0x90000
    cld

    ; ------------------------------------------------------------
    ; Zero .bss.
    ; The bootloader only loads the file image, so static variables
    ; that C expects to start at zero would otherwise hold whatever
    ; was in RAM. QEMU happens to start with zeroed RAM; real
    ; hardware does not.
    ; ------------------------------------------------------------

    mov edi, bss_start
    mov ecx, kernel_end
    sub ecx, edi
    xor eax, eax
    rep stosb

    call kernel_main

hang:
    cli
    hlt
    jmp hang

section .note.GNU-stack noalloc noexec nowrite progbits
