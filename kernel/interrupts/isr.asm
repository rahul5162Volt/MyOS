bits 32

global isr0
global isr1
global isr2
global isr3
global isr4
global isr5
global isr6
global isr7
global isr8
global isr9
global isr10
global isr11
global isr12
global isr13
global isr14
global isr15
global isr16
global isr17
global isr18
global isr19
global isr20
global isr21
global isr22
global isr23
global isr24
global isr25
global isr26
global isr27
global isr28
global isr29
global isr30
global isr31

global isr_syscall
global isr_spurious

global irq0
global irq1
global irq2
global irq3
global irq4
global irq5
global irq6
global irq7
global irq8
global irq9
global irq10
global irq11
global irq12
global irq13
global irq14
global irq15

extern exception_handler
extern irq_dispatch
extern syscall_dispatch

section .text

; The local APIC's spurious vector: no handler and no end of interrupt.
isr_spurious:
    iret

; User code can leave anything in the data segment registers, so each
; interrupt saves them, loads the kernel's and puts them back.
%macro SAVE_SEGMENTS 0
    push ds
    push es
    push fs
    push gs
    mov ax, 0x10            ; kernel data selector
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
%endmacro

%macro RESTORE_SEGMENTS 0
    pop gs
    pop fs
    pop es
    pop ds
%endmacro

; Exceptions without CPU-pushed error code

isr0:
    push dword 0
    push dword 0
    jmp exception_common

isr1:
    push dword 0
    push dword 1
    jmp exception_common

isr2:
    push dword 0
    push dword 2
    jmp exception_common

isr3:
    push dword 0
    push dword 3
    jmp exception_common

isr4:
    push dword 0
    push dword 4
    jmp exception_common

isr5:
    push dword 0
    push dword 5
    jmp exception_common

isr6:
    push dword 0
    push dword 6
    jmp exception_common

isr7:
    push dword 0
    push dword 7
    jmp exception_common

isr9:
    push dword 0
    push dword 9
    jmp exception_common

isr15:
    push dword 0
    push dword 15
    jmp exception_common

isr16:
    push dword 0
    push dword 16
    jmp exception_common

isr18:
    push dword 0
    push dword 18
    jmp exception_common

isr19:
    push dword 0
    push dword 19
    jmp exception_common

isr20:
    push dword 0
    push dword 20
    jmp exception_common

isr22:
    push dword 0
    push dword 22
    jmp exception_common

isr23:
    push dword 0
    push dword 23
    jmp exception_common

isr24:
    push dword 0
    push dword 24
    jmp exception_common

isr25:
    push dword 0
    push dword 25
    jmp exception_common

isr26:
    push dword 0
    push dword 26
    jmp exception_common

isr27:
    push dword 0
    push dword 27
    jmp exception_common

isr28:
    push dword 0
    push dword 28
    jmp exception_common

isr31:
    push dword 0
    push dword 31
    jmp exception_common


; Exceptions with CPU-pushed error code

isr8:
    push dword 8
    jmp exception_common

isr10:
    push dword 10
    jmp exception_common

isr11:
    push dword 11
    jmp exception_common

isr12:
    push dword 12
    jmp exception_common

isr13:
    push dword 13
    jmp exception_common

isr14:
    push dword 14
    jmp exception_common

isr17:
    push dword 17
    jmp exception_common

isr21:
    push dword 21
    jmp exception_common

isr29:
    push dword 29
    jmp exception_common

isr30:
    push dword 30
    jmp exception_common

irq0:
    push dword 32
    jmp irq_common

irq1:
    push dword 33
    jmp irq_common

irq2:
    push dword 34
    jmp irq_common

irq3:
    push dword 35
    jmp irq_common

irq4:
    push dword 36
    jmp irq_common

irq5:
    push dword 37
    jmp irq_common

irq6:
    push dword 38
    jmp irq_common

irq7:
    push dword 39
    jmp irq_common

irq8:
    push dword 40
    jmp irq_common

irq9:
    push dword 41
    jmp irq_common

irq10:
    push dword 42
    jmp irq_common

irq11:
    push dword 43
    jmp irq_common

irq12:
    push dword 44
    jmp irq_common

irq13:
    push dword 45
    jmp irq_common

irq14:
    push dword 46
    jmp irq_common

irq15:
    push dword 47
    jmp irq_common


; int 0x80. Same stack layout as an exception (exception_frame_t), so
; the dispatcher can read the arguments and set the saved eax.
isr_syscall:
    push dword 0            ; no error code
    push dword 0x80         ; vector
    pusha
    SAVE_SEGMENTS
    cld

    push esp
    call syscall_dispatch
    add esp, 4

    RESTORE_SEGMENTS
    popa

    add esp, 8

    iretd


irq_common:
    cli
    pusha
    SAVE_SEGMENTS
    cld

    ; irq_dispatch sends the EOI itself, before any thread switch.
    push dword [esp + 48]   ; vector
    call irq_dispatch
    add esp, 4

    RESTORE_SEGMENTS
    popa

    add esp, 4

    iretd


exception_common:
    cli
    pusha
    SAVE_SEGMENTS
    cld

    push esp
    call exception_handler
    add esp, 4

    RESTORE_SEGMENTS
    popa

    add esp, 8

    iretd
section .note.GNU-stack noalloc noexec nowrite progbits
