bits 32

; int arch_test_interrupt_registers(void)
;
; Fills every register but the stack pointer with its own value, sleeps
; through a few interrupts and checks that the handlers gave each one
; back. Interrupts must be on.

global arch_test_interrupt_registers

section .text

%define ROUNDS 3

%macro FOR_EACH 1
    %1 eax, 0x11111111
    %1 ebx, 0x22222222
    %1 ecx, 0x33333333
    %1 edx, 0x44444444
    %1 esi, 0x55555555
    %1 edi, 0x66666666
    %1 ebp, 0x77777777
%endmacro

%macro LOAD 2
    mov %1, %2
%endmacro

%macro CHECK 2
    cmp %1, %2
    jne .wrong
%endmacro

arch_test_interrupt_registers:
    push ebx
    push ebp
    push esi
    push edi

    FOR_EACH LOAD
%rep ROUNDS
    hlt
%endrep
    FOR_EACH CHECK

    mov eax, 1
    jmp .done
.wrong:
    xor eax, eax
.done:
    pop edi
    pop esi
    pop ebp
    pop ebx
    ret

section .note.GNU-stack noalloc noexec nowrite progbits
