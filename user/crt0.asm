; Where every program starts: calls main() and exits with its result.
; The kernel provides the stack; registers start at zero.

bits 32

SYS_EXIT equ 0                  ; keep in sync with syscall_numbers.h

section .text

global _start
extern main

_start:
    and esp, -16                ; the alignment C code expects
    call main
    mov ebx, eax
    mov eax, SYS_EXIT
    int 0x80

section .note.GNU-stack noalloc noexec nowrite progbits
