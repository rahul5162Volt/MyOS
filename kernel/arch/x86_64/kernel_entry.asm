; Start of the 64-bit kernel, at physical 0x10000. Two ways in:
;   offset 0: 32-bit protected mode, paging off (stage 2, and the UEFI
;             loader on five-level firmware);
;   offset 8: long mode with low memory identity-mapped (UEFI loader).
; Both build the boot page tables and call kernel_main in the top 2 GiB.

global start
extern kernel_main
extern bss_start
extern kernel_end

; Keep in sync with vm_layout.h and linker.ld in this folder.
KERNEL_VIRTUAL_BASE    equ 0xFFFFFFFF80000000
KERNEL_DIRECT_MAP_BASE equ 0xFFFF800000000000

; Physical top of the boot kernel stack (see boot/memory.inc).
KERNEL_STACK_TOP_PHYS  equ 0x90000

ENTRY_PRESENT  equ 0x001
ENTRY_WRITABLE equ 0x002
ENTRY_LARGE    equ 0x080            ; 2 MiB page
TABLE          equ ENTRY_PRESENT | ENTRY_WRITABLE

CR0_PG   equ 0x80000000
CR0_WP   equ 0x00010000
CR4_PAE  equ 0x00000020
EFER_MSR equ 0xC0000080
EFER_LME equ 0x00000100

CODE_SELECTOR equ 0x08
DATA_SELECTOR equ 0x10

; Converts a linked (virtual) address to the physical address it is
; loaded at.
%define PHYS(address) ((address) - KERNEL_VIRTUAL_BASE)

section .text.entry

bits 32
start:
    jmp near start32

    ; boot/memory.inc: KERNEL_ENTRY64_OFFSET
    times 8 - ($ - start) db 0x90
bits 64
    jmp near start64

; ---- from protected mode ----------------------------------------
bits 32
start32:
    cld
    mov edi, PHYS(bss_start)
    mov ecx, PHYS(kernel_end)
    sub ecx, edi
    xor eax, eax
    rep stosb

    mov dword [PHYS(boot_pml4)], PHYS(boot_pdpt_low) + TABLE
    mov dword [PHYS(boot_pml4) + 256 * 8], PHYS(boot_pdpt_low) + TABLE
    mov dword [PHYS(boot_pml4) + 511 * 8], PHYS(boot_pdpt_high) + TABLE
    mov dword [PHYS(boot_pdpt_low)], PHYS(boot_directory) + TABLE
    mov dword [PHYS(boot_pdpt_high) + 510 * 8], PHYS(boot_directory) + TABLE

    mov edi, PHYS(boot_directory)
    mov eax, TABLE | ENTRY_LARGE
    mov ecx, 512
.fill_directory:
    mov [edi], eax
    add eax, 0x200000
    add edi, 8
    loop .fill_directory

    mov eax, CR4_PAE
    mov cr4, eax
    mov eax, PHYS(boot_pml4)
    mov cr3, eax
    mov ecx, EFER_MSR
    rdmsr
    or eax, EFER_LME
    wrmsr
    mov eax, cr0
    or eax, CR0_PG | CR0_WP
    mov cr0, eax

    lgdt [PHYS(gdt_pointer_low)]
    jmp CODE_SELECTOR:PHYS(long_mode)

; ---- from long mode ---------------------------------------------
bits 64
start64:
    cld
    ; Whole 64-bit registers: these addresses don't fit a signed dword.
    mov rdi, PHYS(bss_start)
    mov rcx, PHYS(kernel_end)
    sub rcx, rdi
    xor eax, eax
    rep stosb

    mov rdi, PHYS(boot_pml4)
    mov rax, PHYS(boot_pdpt_low) + TABLE
    mov [rdi], rax
    mov [rdi + 256 * 8], rax
    mov rax, PHYS(boot_pdpt_high) + TABLE
    mov [rdi + 511 * 8], rax
    mov rax, PHYS(boot_directory) + TABLE
    mov rdi, PHYS(boot_pdpt_low)
    mov [rdi], rax
    mov rdi, PHYS(boot_pdpt_high)
    mov [rdi + 510 * 8], rax

    mov rdi, PHYS(boot_directory)
    mov eax, TABLE | ENTRY_LARGE
    mov ecx, 512
.fill_directory:
    mov [rdi], rax
    add rax, 0x200000
    add rdi, 8
    loop .fill_directory

    mov rax, PHYS(boot_pml4)
    mov cr3, rax
    mov rax, cr0
    or rax, CR0_WP
    mov cr0, rax

    mov rax, PHYS(gdt_pointer_low)
    lgdt [rax]
    mov rax, PHYS(long_mode)
    push CODE_SELECTOR
    push rax
    o64 retf

; ---- both: 64-bit, still at the load address --------------------
long_mode:
    mov rax, higher_half
    jmp rax

higher_half:
    lgdt [rel gdt_pointer]

    mov eax, DATA_SELECTOR
    mov ds, ax
    mov es, ax
    mov ss, ax
    xor eax, eax
    mov fs, ax
    mov gs, ax

    ; The same physical stack as before, through the direct map.
    mov rsp, KERNEL_DIRECT_MAP_BASE + KERNEL_STACK_TOP_PHYS
    xor ebp, ebp
    call kernel_main

.hang:
    cli
    hlt
    jmp .hang

; Flat code and data. A table of the kernel's own, with a TSS and the
; user segments, comes with interrupts (#99).
section .data

align 8
gdt:
    dq 0
    dq 0x00AF9A000000FFFF           ; 64-bit code
    dq 0x00CF92000000FFFF           ; data
gdt_end:

gdt_pointer:
    dw gdt_end - gdt - 1
    dq gdt

; For the load address, before the jump to the top 2 GiB.
gdt_pointer_low:
    dw gdt_end - gdt - 1
    dq PHYS(gdt)

section .bss nobits alloc noexec write align=4096

alignb 4096
boot_pml4:      resb 4096
boot_pdpt_low:  resb 4096
boot_pdpt_high: resb 4096
boot_directory: resb 4096

section .note.GNU-stack noalloc noexec nowrite progbits
