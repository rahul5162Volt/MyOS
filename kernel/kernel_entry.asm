bits 32

global start
global boot_page_directory
extern kernel_main
extern bss_start
extern kernel_end

; Keep in sync with kernel/memory/vm_layout.h and linker/linker.ld.
KERNEL_VIRTUAL_BASE   equ 0xC0000000
KERNEL_PDE_INDEX      equ (KERNEL_VIRTUAL_BASE >> 22)     ; 768
DIRECT_MAP_PDE_COUNT  equ 192                             ; 192 x 4 MiB = 768 MiB

; Physical top of the boot kernel stack (see boot/memory.inc).
KERNEL_STACK_TOP_PHYS equ 0x90000

PDE_PRESENT   equ 0x001
PDE_WRITABLE  equ 0x002
PDE_LARGE     equ 0x080       ; 4 MiB page (needs CR4.PSE)

CR0_PG        equ 0x80000000
CR4_PSE       equ 0x00000010

; Converts a linked (virtual) address to the physical address it is
; loaded at. Needed until paging is on.
%define PHYS(address) ((address) - KERNEL_VIRTUAL_BASE)

; Placed in its own section so the linker script keeps it first, at
; physical 0x10000 where stage 2 jumps.
section .text.entry

start:
    ; Paging is off: everything here uses physical addresses.
    cld

    ; ------------------------------------------------------------
    ; Zero .bss (this also clears the boot page directory).
    ; The bootloader only loads the file image, so static variables
    ; that C expects to start at zero would otherwise hold whatever
    ; was in RAM. QEMU happens to start with zeroed RAM; real
    ; hardware does not.
    ; ------------------------------------------------------------

    mov edi, PHYS(bss_start)
    mov ecx, kernel_end
    sub ecx, bss_start
    xor eax, eax
    rep stosb

    ; ------------------------------------------------------------
    ; Boot page directory, made of 4 MiB pages:
    ;   0x00000000 - 0x003FFFFF -> physical 0 (identity, so the next
    ;                              few instructions keep running)
    ;   0xC0000000 - 0xEFFFFFFF -> physical 0 - 768 MiB (direct map)
    ; paging_initialize() replaces it with the real kernel directory.
    ; ------------------------------------------------------------

    mov edi, PHYS(boot_page_directory)

    mov dword [edi], PDE_PRESENT | PDE_WRITABLE | PDE_LARGE

    lea edi, [edi + KERNEL_PDE_INDEX * 4]
    mov eax, PDE_PRESENT | PDE_WRITABLE | PDE_LARGE
    mov ecx, DIRECT_MAP_PDE_COUNT

.fill_direct_map:
    mov [edi], eax
    add eax, 0x00400000
    add edi, 4
    loop .fill_direct_map

    mov eax, cr4
    or eax, CR4_PSE
    mov cr4, eax

    mov eax, PHYS(boot_page_directory)
    mov cr3, eax

    mov eax, cr0
    or eax, CR0_PG
    mov cr0, eax

    ; Jump to the linked (higher-half) address.
    mov eax, .higher_half
    jmp eax

.higher_half:
    ; Same physical stack as before, through the direct map.
    mov esp, KERNEL_STACK_TOP_PHYS + KERNEL_VIRTUAL_BASE

    call kernel_main

hang:
    cli
    hlt
    jmp hang

section .bss nobits alloc noexec write align=4096

alignb 4096
boot_page_directory:
    resb 4096

section .note.GNU-stack noalloc noexec nowrite progbits
