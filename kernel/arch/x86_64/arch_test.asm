bits 64

; int arch_test_interrupt_registers(void)
;
; Fills every register but the stack pointer with its own value, sleeps
; through a few interrupts and checks that the handlers gave each one
; back. Interrupts must be on.

global arch_test_interrupt_registers

section .text

%define ROUNDS 3

%macro FOR_EACH 1
    %1 rax, 0x11111111
    %1 rbx, 0x22222222
    %1 rcx, 0x33333333
    %1 rdx, 0x44444444
    %1 rsi, 0x55555555
    %1 rdi, 0x66666666
    %1 rbp, 0x77777777
    %1 r8,  0x08080808
    %1 r9,  0x09090909
    %1 r10, 0x10101010
    %1 r11, 0x1B1B1B1B
    %1 r12, 0x12121212
    %1 r13, 0x13131313
    %1 r14, 0x14141414
    %1 r15, 0x15151515
%endmacro

%macro LOAD 2
    mov %1, %2
%endmacro

%macro CHECK 2
    cmp %1, %2
    jne .wrong
%endmacro

arch_test_interrupt_registers:
    push rbx
    push rbp
    push r12
    push r13
    push r14
    push r15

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
    pop r15
    pop r14
    pop r13
    pop r12
    pop rbp
    pop rbx
    ret

section .note.GNU-stack noalloc noexec nowrite progbits
