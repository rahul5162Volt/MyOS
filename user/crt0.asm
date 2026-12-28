; Where every program starts: calls main(argc, argv) and exits with its
; result. The kernel provides the stack, with argc and argv on it;
; registers start at zero.

bits 32

SYS_EXIT equ 0                  ; keep in sync with syscall_numbers.h

section .text

global _start
extern main

_start:
    mov eax, [esp]              ; argc
    lea edx, [esp + 4]          ; argv
    and esp, -16                ; the alignment C code expects at the call
    sub esp, 8
    push edx
    push eax
    call main
    mov ebx, eax
    mov eax, SYS_EXIT
    int 0x80

section .note.GNU-stack noalloc noexec nowrite progbits
