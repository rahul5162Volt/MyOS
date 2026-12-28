bits 32

section .text

global context_switch
global thread_trampoline

extern thread_start

; ------------------------------------------------------------------
; void context_switch(uintptr_t* old_stack_pointer, uintptr_t new_stack_pointer)
;
; Saves the callee-saved registers on the current stack, stores the
; stack pointer in *old_esp, switches to new_esp and restores that
; thread's registers. "ret" then continues wherever the other thread
; last called context_switch (or in thread_trampoline for a new one).
; Called with interrupts disabled.
; ------------------------------------------------------------------
context_switch:
    mov eax, [esp + 4]      ; old_esp
    mov edx, [esp + 8]      ; new_esp

    push ebp
    push ebx
    push esi
    push edi

    mov [eax], esp
    mov esp, edx

    pop edi
    pop esi
    pop ebx
    pop ebp

    ret

; ------------------------------------------------------------------
; First code a new thread runs. Its stack was built so that
; context_switch "returns" here with interrupts still disabled.
; ------------------------------------------------------------------
thread_trampoline:
    sti
    call thread_start       ; never returns
.hang:
    cli
    hlt
    jmp .hang

section .note.GNU-stack noalloc noexec nowrite progbits
