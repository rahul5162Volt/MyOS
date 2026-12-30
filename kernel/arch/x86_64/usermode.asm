bits 64

section .text

global cpu_enter_user_mode

USER_CODE_SELECTOR      equ 0x1B    ; 32-bit code: keep in sync with gdt.h
USER_CODE_64_SELECTOR   equ 0x3B
USER_DATA_SELECTOR equ 0x23
RFLAGS_USER        equ 0x202    ; interrupts on, IOPL 0

; void cpu_enter_user_mode(uintptr_t entry, uintptr_t stack_top, int wide),
; see arch.h
;
; The code selector decides how the program runs: in 64-bit mode if
; `wide`, else in compatibility mode. There is no instruction that just lowers the
; privilege level, so we build the frame an interrupt from ring 3 would
; have left and iretq.
cpu_enter_user_mode:
    cli                         ; no interrupt while DS is half changed

    mov ax, USER_DATA_SELECTOR
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax

    push qword USER_DATA_SELECTOR   ; ss
    push rsi                        ; rsp
    push qword RFLAGS_USER
    mov eax, USER_CODE_SELECTOR
    mov ecx, USER_CODE_64_SELECTOR
    test edx, edx
    cmovnz eax, ecx
    push rax                        ; cs
    push rdi                        ; rip

    ; Leave no kernel values behind.
    xor eax, eax
    xor ebx, ebx
    xor ecx, ecx
    xor edx, edx
    xor esi, esi
    xor edi, edi
    xor ebp, ebp
    xor r8d, r8d
    xor r9d, r9d
    xor r10d, r10d
    xor r11d, r11d
    xor r12d, r12d
    xor r13d, r13d
    xor r14d, r14d
    xor r15d, r15d

    iretq

section .note.GNU-stack noalloc noexec nowrite progbits
