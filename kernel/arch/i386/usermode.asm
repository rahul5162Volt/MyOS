bits 32

section .text

global cpu_enter_user_mode

USER_CODE_SELECTOR equ 0x1B     ; keep in sync with gdt.h
USER_DATA_SELECTOR equ 0x23
EFLAGS_USER        equ 0x202    ; interrupts on, IOPL 0

; void cpu_enter_user_mode(uintptr_t entry, uintptr_t stack_top), see arch.h
;
; There is no instruction that just lowers the privilege level, so we
; build the frame an interrupt from ring 3 would have left and iretd.
cpu_enter_user_mode:
    cli                         ; no interrupt while DS is half changed
    mov ecx, [esp + 4]          ; entry
    mov edx, [esp + 8]          ; stack_top

    mov ax, USER_DATA_SELECTOR
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax

    push dword USER_DATA_SELECTOR   ; ss
    push edx                        ; esp
    push dword EFLAGS_USER
    push dword USER_CODE_SELECTOR   ; cs
    push ecx                        ; eip

    ; Leave no kernel values behind.
    xor eax, eax
    xor ebx, ebx
    xor ecx, ecx
    xor edx, edx
    xor esi, esi
    xor edi, edi
    xor ebp, ebp

    iretd

section .note.GNU-stack noalloc noexec nowrite progbits
