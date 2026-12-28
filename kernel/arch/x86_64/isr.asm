bits 64

; Every exception and IRQ builds an exception_frame_t (see
; exception_frame.h): the processor pushes SS, RSP, RFLAGS, CS and RIP
; and aligns the stack to 16 first; with the error code, the vector and
; 15 registers it is still aligned at the calls below.

global isr_stubs
global isr_spurious

extern exception_handler
extern irq_dispatch

section .text

; The local APIC's spurious vector: no handler and no end of interrupt.
isr_spurious:
    iretq

%assign vector 0
%rep 48
stub_ %+ vector:
%if vector == 8 || (vector >= 10 && vector <= 14) || vector == 17 || vector == 21 || vector == 29 || vector == 30
    ; the processor pushed the error code
%else
    push 0
%endif
    push vector
%if vector < 32
    jmp exception_common
%else
    jmp irq_common
%endif
%assign vector vector + 1
%endrep

%macro SAVE_REGISTERS 0
    push rax
    push rbx
    push rcx
    push rdx
    push rsi
    push rdi
    push rbp
    push r8
    push r9
    push r10
    push r11
    push r12
    push r13
    push r14
    push r15
    cld
%endmacro

%macro RESTORE_REGISTERS 0
    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    pop r9
    pop r8
    pop rbp
    pop rdi
    pop rsi
    pop rdx
    pop rcx
    pop rbx
    pop rax
    add rsp, 16             ; vector and error code
%endmacro

irq_common:
    SAVE_REGISTERS
    ; irq_dispatch sends the EOI itself, before any thread switch.
    mov rdi, [rsp + 15 * 8] ; vector
    call irq_dispatch
    RESTORE_REGISTERS
    iretq

exception_common:
    SAVE_REGISTERS
    mov rdi, rsp
    call exception_handler
    RESTORE_REGISTERS
    iretq

section .rodata

align 8
isr_stubs:
%assign vector 0
%rep 48
    dq stub_ %+ vector
%assign vector vector + 1
%endrep

section .note.GNU-stack noalloc noexec nowrite progbits
