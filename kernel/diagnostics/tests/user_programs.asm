; Small ring 3 programs for the user mode tests. The test copies one
; into a process at USER_CODE, so they must not depend on where they
; are linked: only relative jumps and the fixed user addresses below.
; The programs without system calls end by faulting.

bits 32

USER_DATA equ 0x00500000        ; keep in sync with kernel_test_user.c

; Offsets in the data page.
CS_SEEN equ 0
SS_SEEN equ 4
STACK_OK equ 8
AFTER   equ 12                  ; written only if a bad access got through
STOP    equ 16
COUNT   equ 20                  ; one counter per thread
RESULT  equ 32                  ; results of the system call tests
LETTER  equ 96                  ; which program this copy is
ADDRESS equ 100                 ; what the isolation programs go after
LENGTH  equ 104
TEXT    equ 256                 ; scratch for text to write

USER_STACK equ 0x00600000       ; keep in sync with kernel_test_user.c

; Keep in sync with syscall_numbers.h.
SYS_EXIT   equ 0
SYS_WRITE  equ 1
SYS_SLEEP  equ 2
SYS_GETPID equ 3
SYS_YIELD  equ 4
SYS_UPTIME equ 5
SYS_READ_KEY equ 6
SYS_TIME   equ 7
SYS_OPEN   equ 8
SYS_READ   equ 9
SYS_CLOSE  equ 10
SYS_STAT   equ 11
SYS_READ_DIR equ 12
SYS_CREATE equ 13
SYS_FILE_WRITE equ 14
SYS_DELETE equ 15

; SYSCALL number [, ebx [, ecx [, edx]]]
%macro SYSCALL 1-4
    %if %0 > 1
    mov ebx, %2
    %endif
    %if %0 > 2
    mov ecx, %3
    %endif
    %if %0 > 3
    mov edx, %4
    %endif
    mov eax, %1
    int 0x80
%endmacro

%macro STORE 1                  ; eax -> result number %1
    mov [USER_DATA + RESULT + %1 * 4], eax
%endmacro

%macro PROGRAM 1
global user_program_%1
global user_program_%1_end
user_program_%1:
%endmacro

%macro END_PROGRAM 1
user_program_%1_end:
%endmacro

section .rodata

; Offsets in the data page for the file program. The kernel test puts
; the paths there.
FILE_PATH equ 128
ROOT_PATH equ 160
FILE_DATA equ 256
FILE_STAT equ 320
DIR_ENTRY equ 512

; Each copy fills the floating-point registers from its letter, then
; checks them again and again while other copies do the same. RESULT 0
; is 1 if they started empty and nothing changed them. ADDRESS says
; whether the CPU has SSE.
FPU_ENV    equ TEXT             ; 28 bytes
FPU_WORD   equ TEXT + 32        ; control word to load
FPU_SEEN   equ TEXT + 36
FPU_MXCSR  equ TEXT + 40

PROGRAM fpu_keep
    fnstenv [USER_DATA + FPU_ENV]
    cmp word [USER_DATA + FPU_ENV], 0x037F      ; control word after FNINIT
    jne .done
    cmp word [USER_DATA + FPU_ENV + 8], 0xFFFF  ; every register empty
    jne .done

    mov eax, [USER_DATA + LETTER]
    and eax, 3
    mov ebx, eax
    shl ebx, 10                 ; the x87 rounding mode
    or ebx, 0x037F
    mov [USER_DATA + FPU_WORD], ebx
    fldcw [USER_DATA + FPU_WORD]
    fild dword [USER_DATA + LETTER]

    cmp dword [USER_DATA + ADDRESS], 0
    je .filled
    movd xmm0, [USER_DATA + LETTER]
    movd xmm7, [USER_DATA + LETTER]
    shl eax, 13                 ; and the SSE one
    or eax, 0x1F80
    mov [USER_DATA + FPU_MXCSR], eax
    ldmxcsr [USER_DATA + FPU_MXCSR]

.filled:
    mov ebp, 50
.again:
    SYSCALL SYS_YIELD
    mov ecx, 100000             ; long enough to be preempted
.spin:
    dec ecx
    jnz .spin

    fist dword [USER_DATA + FPU_SEEN]
    mov eax, [USER_DATA + LETTER]
    cmp eax, [USER_DATA + FPU_SEEN]
    jne .done
    fnstcw [USER_DATA + FPU_SEEN]
    mov ax, [USER_DATA + FPU_WORD]
    cmp ax, [USER_DATA + FPU_SEEN]
    jne .done

    cmp dword [USER_DATA + ADDRESS], 0
    je .next
    movd eax, xmm0
    cmp eax, [USER_DATA + LETTER]
    jne .done
    movd eax, xmm7
    cmp eax, [USER_DATA + LETTER]
    jne .done
    stmxcsr [USER_DATA + FPU_SEEN]
    mov eax, [USER_DATA + FPU_SEEN]
    and eax, ~0x3F              ; without the exception flags
    cmp eax, [USER_DATA + FPU_MXCSR]
    jne .done

.next:
    dec ebp
    jnz .again

    mov eax, 1
    STORE 0
.done:
    SYSCALL SYS_EXIT, 0
END_PROGRAM fpu_keep

; Unmasks "divide by zero" and divides by zero.
PROGRAM fpu_fault
    mov dword [USER_DATA + TEXT], 0x037B
    fldcw [USER_DATA + TEXT]
    fld1
    fldz
    fdivp st1, st0
    fwait
    mov dword [USER_DATA + AFTER], 1
    ud2
END_PROGRAM fpu_fault

; Reads a file in two parts, stats it, lists the root and leaves a file
; open behind.
PROGRAM sys_files
    SYSCALL SYS_OPEN, USER_DATA + FILE_PATH
    STORE 0
    mov esi, eax
    SYSCALL SYS_READ, esi, USER_DATA + FILE_DATA, 6
    STORE 1
    SYSCALL SYS_READ, esi, USER_DATA + FILE_DATA + 6, 32
    STORE 2
    SYSCALL SYS_READ, esi, USER_DATA + FILE_DATA, 32
    STORE 3
    SYSCALL SYS_CLOSE, esi
    STORE 4
    SYSCALL SYS_READ, esi, USER_DATA + FILE_DATA, 32
    STORE 5
    SYSCALL SYS_STAT, USER_DATA + FILE_PATH, USER_DATA + FILE_STAT
    STORE 6
    SYSCALL SYS_OPEN, USER_DATA + ROOT_PATH
    STORE 7
    mov esi, eax
    xor edi, edi                ; entries listed
.next:
    SYSCALL SYS_READ_DIR, esi, USER_DATA + DIR_ENTRY
    cmp eax, 1
    jne .listed
    inc edi
    jmp .next
.listed:
    STORE 8
    mov eax, edi
    STORE 9
    SYSCALL SYS_OPEN, USER_DATA + FILE_PATH
    STORE 10
    SYSCALL SYS_EXIT, 7
    ud2
END_PROGRAM sys_files

; Writes a file in two parts, reads it back and deletes it. The data page
; holds the path and, at FILE_STAT, the 8 bytes to write.
PROGRAM sys_write_file
    SYSCALL SYS_CREATE, USER_DATA + FILE_PATH
    STORE 0
    mov esi, eax
    SYSCALL SYS_FILE_WRITE, esi, USER_DATA + FILE_STAT, 5
    STORE 1
    SYSCALL SYS_FILE_WRITE, esi, USER_DATA + FILE_STAT + 5, 3
    STORE 2
    SYSCALL SYS_DELETE, USER_DATA + FILE_PATH       ; still open
    STORE 3
    SYSCALL SYS_CLOSE, esi
    STORE 4
    SYSCALL SYS_OPEN, USER_DATA + FILE_PATH
    STORE 5
    mov esi, eax
    SYSCALL SYS_READ, esi, USER_DATA + FILE_DATA, 32
    STORE 6
    SYSCALL SYS_FILE_WRITE, esi, USER_DATA + FILE_STAT, 1 ; opened for reading
    STORE 7
    SYSCALL SYS_CLOSE, esi
    SYSCALL SYS_DELETE, USER_DATA + FILE_PATH
    STORE 8
    SYSCALL SYS_OPEN, USER_DATA + FILE_PATH
    STORE 9
    SYSCALL SYS_EXIT, 7
    ud2
END_PROGRAM sys_write_file

; Writes from memory it doesn't own.
PROGRAM sys_bad_file_write
    SYSCALL SYS_CREATE, USER_DATA + FILE_PATH
    SYSCALL SYS_FILE_WRITE, eax, [USER_DATA + ADDRESS], 16
    mov dword [USER_DATA + AFTER], 1
    ud2
END_PROGRAM sys_bad_file_write

; One file call with a pointer the kernel must refuse. The address is in
; the data page.
PROGRAM sys_bad_path
    SYSCALL SYS_OPEN, [USER_DATA + ADDRESS]
    mov dword [USER_DATA + AFTER], 1
    ud2
END_PROGRAM sys_bad_path

PROGRAM sys_bad_read
    SYSCALL SYS_OPEN, USER_DATA + FILE_PATH
    SYSCALL SYS_READ, eax, [USER_DATA + ADDRESS], 16
    mov dword [USER_DATA + AFTER], 1
    ud2
END_PROGRAM sys_bad_read

PROGRAM sys_bad_stat
    SYSCALL SYS_STAT, USER_DATA + FILE_PATH, [USER_DATA + ADDRESS]
    mov dword [USER_DATA + AFTER], 1
    ud2
END_PROGRAM sys_bad_stat

; Waits for two key events and keeps them.
PROGRAM sys_read_key
    SYSCALL SYS_READ_KEY
    STORE 0
    SYSCALL SYS_READ_KEY
    STORE 1
    SYSCALL SYS_EXIT, 7
    ud2
END_PROGRAM sys_read_key

; Asks what time it is.
PROGRAM sys_time
    SYSCALL SYS_TIME
    STORE 0
    SYSCALL SYS_EXIT, 7
    ud2
END_PROGRAM sys_time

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

; getpid, uptime, sleep, an unknown number, and that a call changes no
; register but eax.
PROGRAM sys_basics
    SYSCALL SYS_GETPID
    STORE 0
    SYSCALL SYS_UPTIME
    STORE 1
    SYSCALL SYS_SLEEP, 100
    STORE 2
    SYSCALL SYS_UPTIME
    STORE 3
    SYSCALL 999
    STORE 4

    xor eax, eax
    mov fs, ax
    mov ebx, 0xB0B0B0B0
    mov ecx, 0xC1C1C1C1
    mov edx, 0xD2D2D2D2
    mov esi, 0x51515151
    mov edi, 0xD1D1D1D1
    mov ebp, 0xBEBEBEBE
    mov eax, SYS_YIELD
    int 0x80
    test eax, eax
    jnz .done
    cmp ebx, 0xB0B0B0B0
    jne .done
    cmp ecx, 0xC1C1C1C1
    jne .done
    cmp edx, 0xD2D2D2D2
    jne .done
    cmp esi, 0x51515151
    jne .done
    cmp edi, 0xD1D1D1D1
    jne .done
    cmp ebp, 0xBEBEBEBE
    jne .done
    mov ax, fs
    test ax, ax
    jnz .done
    mov ax, ds
    cmp ax, 0x23
    jne .done
    mov dword [USER_DATA + RESULT + 5 * 4], 1
.done:
    SYSCALL SYS_EXIT, 0x1234    ; only the low 8 bits count
    ud2
END_PROGRAM sys_basics

; Where a label of sys_write and sys_print ends up once loaded.
%define AT_WRITE(label) (0x00400000 + (label - user_program_sys_write))
%define AT_PRINT(label) (0x00400000 + (label - user_program_sys_print))

; write: good and oversized buffers.
PROGRAM sys_write
    SYSCALL SYS_WRITE, AT_WRITE(.hello), .hello_end - .hello
    STORE 0
    SYSCALL SYS_WRITE, 0, 0                         ; nothing to read
    STORE 6

    ; A valid buffer across two pages of the stack.
    mov dword [USER_STACK + 0x1000 - 4], 'spli'
    mov dword [USER_STACK + 0x1000], 't ok'
    mov byte [USER_STACK + 0x1004], 10
    SYSCALL SYS_WRITE, USER_STACK + 0x1000 - 4, 9
    STORE 7

    ; Longer than one call takes.
    mov edi, USER_DATA + TEXT
    mov al, '.'
    mov ecx, 300
    rep stosb
    SYSCALL SYS_WRITE, USER_DATA + TEXT, 300
    STORE 8
    SYSCALL SYS_WRITE, AT_WRITE(.hello_end - 1), 1  ; newline
    SYSCALL SYS_EXIT, 0
    ud2
.hello:
    db "hello from ring 3", 10
.hello_end:
END_PROGRAM sys_write

; One thread calls exit while the other one spins.
PROGRAM sys_exit
    mov eax, esp
    shr eax, 12
    test eax, 1                 ; stack top at USER_STACK + one page
    jnz .leave
.spin:
    jmp .spin
.leave:
    SYSCALL SYS_SLEEP, 20
    SYSCALL SYS_EXIT, 7
    ud2
END_PROGRAM sys_exit

; A vector that isn't the system call gate is a protection fault.
PROGRAM sys_bad_gate
    int 0x81
    mov dword [USER_DATA + AFTER], 1
    ud2
END_PROGRAM sys_bad_gate

; Prints "program X: line N" three times, sleeping in between.
PROGRAM sys_print
    ; Build the line on the data page.
    mov esi, AT_PRINT(.line)
    mov edi, USER_DATA + TEXT
    mov ecx, .line_end - .line
    rep movsb
    mov al, [USER_DATA + LETTER]
    mov [USER_DATA + TEXT + 8], al
    mov ebp, '1'
.next:
    mov eax, ebp
    mov [USER_DATA + TEXT + 16], al
    SYSCALL SYS_WRITE, USER_DATA + TEXT, .line_end - .line
    SYSCALL SYS_SLEEP, 50
    inc ebp
    cmp ebp, '3'
    jbe .next
    SYSCALL SYS_EXIT, 0
    ud2
.line:
    db "program ?: line ?", 10
.line_end:
END_PROGRAM sys_print

; write with the pointer the test chose. A bad one must not return.
PROGRAM sys_bad_write
    SYSCALL SYS_WRITE, [USER_DATA + ADDRESS], [USER_DATA + LENGTH]
    mov dword [USER_DATA + AFTER], 1
    ud2
END_PROGRAM sys_bad_write

; Reads the chosen address, then writes to it.
PROGRAM poke
    mov ebx, [USER_DATA + ADDRESS]
    mov eax, [ebx]
    STORE 0
    mov dword [ebx], 0x0BADF00D
    mov dword [USER_DATA + AFTER], 1
    ud2
END_PROGRAM poke

; Writes to the chosen address without reading it first.
PROGRAM blind_write
    mov ebx, [USER_DATA + ADDRESS]
    mov dword [ebx], 0x0BADF00D
    mov dword [USER_DATA + AFTER], 1
    ud2
END_PROGRAM blind_write

; Jumps to the chosen address.
PROGRAM jump
    jmp [USER_DATA + ADDRESS]
END_PROGRAM jump

section .note.GNU-stack noalloc noexec nowrite progbits
