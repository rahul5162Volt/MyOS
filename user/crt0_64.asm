; Where every 64-bit program starts: calls main(argc, argv) and exits with
; its result. The kernel provides the stack, with argc and argv on it;
; registers start at zero.

bits 64

SYS_EXIT equ 0                  ; keep in sync with syscall_numbers.h

section .text

global _start
extern main

_start:
    mov rdi, [rsp]              ; argc
    lea rsi, [rsp + 8]          ; argv
    and rsp, -16                ; the alignment C code expects at the call
    call main
    mov ebx, eax
    mov eax, SYS_EXIT
    int 0x80

section .note.GNU-stack noalloc noexec nowrite progbits
