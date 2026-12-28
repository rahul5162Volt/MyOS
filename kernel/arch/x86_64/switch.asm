bits 64

section .text

global context_switch
global thread_trampoline

extern thread_start

; ------------------------------------------------------------------
; void context_switch(uintptr_t* old_stack_pointer, uintptr_t new_stack_pointer)
;
; Saves the callee-saved registers on the current stack, stores the
; stack pointer, switches to the new one and restores that thread's
; registers. "ret" then continues wherever the other thread last called
; context_switch (or in thread_trampoline for a new one). Called with
; interrupts disabled.
; ------------------------------------------------------------------
context_switch:
    push rbp
    push rbx
    push r12
    push r13
    push r14
    push r15

    mov [rdi], rsp
    mov rsp, rsi

    pop r15
    pop r14
    pop r13
    pop r12
    pop rbx
    pop rbp

    ret

; First code a new thread runs, with the stack aligned to 16.
thread_trampoline:
    sti
    call thread_start       ; never returns
.hang:
    cli
    hlt
    jmp .hang

section .note.GNU-stack noalloc noexec nowrite progbits
