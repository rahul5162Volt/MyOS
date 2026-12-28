; KERNEL_SECTORS is passed in by the build (cmake/build_stage2.cmake),
; computed from the size of kernel.bin.
%ifndef KERNEL_SECTORS
%error "KERNEL_SECTORS must be defined by the build"
%endif

%ifndef STAGE2_SECTORS
%define STAGE2_SECTORS 4
%endif

%define KERNEL_START_SECTOR (2 + STAGE2_SECTORS)

[org 0x8000]

bits 16

%include "memory.inc"
%include "vbe.inc"
%include "layout.inc"

%if KERNEL_SECTORS > KERNEL_MAX_SECTORS
%error "Kernel is too large to load below KERNEL_MEMORY_LIMIT"
%endif


; ================================================================
; Stage 2 entry
; ================================================================

start:
    cli

    xor ax, ax
    mov ds, ax
    mov ss, ax
    mov sp, REAL_MODE_STACK
    sti                             ; BIOS USB drivers need interrupts

%ifdef KERNEL64
    call require_long_mode
%endif

    ; Disks first: a failure can still be reported in text mode.
    call disk_load_kernel
    call disk_load_volume

    call vbe_init
    call memory_map_detect

    ; Copy VBE information to the kernel video_info structure
    mov ax, [vbe_pitch]
    mov [VIDEO_INFO_ADDRESS], ax

    mov ax, [vbe_width]
    mov [VIDEO_INFO_ADDRESS + 2], ax

    mov ax, [vbe_height]
    mov [VIDEO_INFO_ADDRESS + 4], ax

    mov al, [vbe_bpp]
    mov [VIDEO_INFO_ADDRESS + 6], al

    mov eax, [vbe_framebuffer]
    mov [VIDEO_INFO_ADDRESS + 8], eax

    ; The kernel finds the ACPI tables itself.
    mov dword [BOOT_RSDP_ADDRESS], 0
    mov dword [BOOT_FIRMWARE_ADDRESS], BOOT_FIRMWARE_BIOS

    cli

    in al, 0x92
    or al, 0x02
    out 0x92, al

    lgdt [gdt_descriptor]

    mov eax, cr0
    or eax, 0x01
    mov cr0, eax

    jmp dword 0x08:protected_mode


%ifdef KERNEL64
; The 64-bit kernel needs long mode: say so while text mode is on.
require_long_mode:
    mov eax, 0x80000000
    cpuid
    cmp eax, 0x80000001
    jb .missing
    mov eax, 0x80000001
    cpuid
    bt edx, 29
    jnc .missing
    ret
.missing:
    mov si, long_mode_message
    jmp boot_fail

long_mode_message: db "MyOS: this processor cannot run the 64-bit kernel", 13, 10, 0
%endif

; ================================================================
; Protected mode
; ================================================================

bits 32

protected_mode:
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax

    mov esp, PROTECTED_MODE_STACK
    cld
    
    ; ------------------------------------------------------------
    ; Jump to kernel
    ; ------------------------------------------------------------

    jmp 0x10000


; ================================================================
; GDT
; ================================================================

gdt_start:
    dq 0

    ; Code segment
    dw 0xFFFF
    dw 0x0000
    db 0x00
    db 10011010b
    db 11001111b
    db 0x00

    ; Data segment
    dw 0xFFFF
    dw 0x0000
    db 0x00
    db 10010010b
    db 11001111b
    db 0x00

gdt_end:

gdt_descriptor:
    dw gdt_end - gdt_start - 1
    dd gdt_start


; ================================================================
; Stage 2 modules
; ================================================================

%include "print.asm"
%include "vbe.asm"
%include "disk.asm"
%include "memory_map.asm"


; ================================================================
; Pad Stage 2 to exactly STAGE2_SECTORS.
; NASM fails with "TIMES value is negative" if Stage 2 outgrows it.
; ================================================================

times (STAGE2_SECTORS * 512) - ($ - $$) db 0
