; Small ring 3 programs for the user mode tests. The test copies one
; into a process at USER_CODE, so they must not depend on where they
; are linked: only relative jumps and the fixed user addresses below.
; They have no system calls yet, so each one ends by faulting.

bits 32

USER_DATA equ 0x00500000        ; keep in sync with kernel_test_user.c

; Offsets in the data page.
CS_SEEN equ 0
SS_SEEN equ 4
STACK_OK equ 8
AFTER   equ 12                  ; written only if a bad access got through
STOP    equ 16
COUNT   equ 20                  ; one counter per thread

%macro PROGRAM 1
global user_program_%1
global user_program_%1_end
user_program_%1:
%endmacro

%macro END_PROGRAM 1
user_program_%1_end:
%endmacro

section .rodata

; Reports the segments it runs with and uses its stack.
PROGRAM report
    mov eax, cs
    mov [USER_DATA + CS_SEEN], eax
    mov eax, ss
    mov [USER_DATA + SS_SEEN], eax
    push dword 0x12345678
    pop eax
    mov [USER_DATA + STACK_OK], eax
    ud2
END_PROGRAM report

PROGRAM privileged
    cli
    mov dword [USER_DATA + AFTER], 1
    ud2
END_PROGRAM privileged

PROGRAM port_io
    in al, 0x60
    mov dword [USER_DATA + AFTER], 1
    ud2
END_PROGRAM port_io

PROGRAM read_kernel
    mov eax, [0xC0010000]
    mov [USER_DATA + AFTER], eax
    ud2
END_PROGRAM read_kernel

; Its own code page is read-only.
PROGRAM write_code
    mov dword [0x00400000], 0
    mov dword [USER_DATA + AFTER], 1
    ud2
END_PROGRAM write_code

; Spins until told to stop, checking on every round that its registers,
; stack and segment registers survive being preempted. ebx picks the
; counter: the thread's stack top tells the two threads apart.
PROGRAM spin
    mov ebx, esp
    shr ebx, 12
    and ebx, 1
    mov esi, 0x51515151
    mov edi, 0xD1D1D1D1
    mov ebp, ebx
    push ebx
    xor eax, eax
    mov fs, ax                  ; a null selector must come back as null
.loop:
    inc dword [USER_DATA + COUNT + ebx * 4]
    cmp [esp], ebp
    jne .broken
    cmp esi, 0x51515151
    jne .broken
    cmp edi, 0xD1D1D1D1
    jne .broken
    mov ax, fs
    test ax, ax
    jnz .broken
    mov ax, ds
    cmp ax, 0x23
    jne .broken
    cmp dword [USER_DATA + STOP], 0
    je .loop
    ud2                         ; vector 6: all was well
.broken:
    int3                        ; vector 13 from ring 3
END_PROGRAM spin

section .note.GNU-stack noalloc noexec nowrite progbits
