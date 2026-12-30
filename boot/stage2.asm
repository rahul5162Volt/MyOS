; The build (cmake/build_stage2.cmake) passes the size of each kernel on
; the disk: KERNEL32_SECTORS, and with KERNEL64 also KERNEL64_SECTORS.
; They are in the boot volume's reserved sectors (boot_volume.inc).
%ifndef KERNEL32_SECTORS
%error "KERNEL32_SECTORS must be defined by the build"
%endif

%ifndef STAGE2_SECTORS
%define STAGE2_SECTORS 4
%endif

[org 0x8000]

bits 16

%include "memory.inc"
%include "vbe.inc"
%include "layout.inc"

%if KERNEL32_SECTORS > KERNEL_MAX_SECTORS
%error "The 32-bit kernel is too large to load below KERNEL_MEMORY_LIMIT"
%endif
%ifdef KERNEL64
%if KERNEL64_SECTORS > KERNEL_MAX_SECTORS
%error "The 64-bit kernel is too large to load below KERNEL_MEMORY_LIMIT"
%endif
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
    call choose_kernel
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
; The 64-bit kernel if the processor has long mode, unless the image
; asks for the 32-bit one (force_32bit below).
choose_kernel:
    cmp byte [force_32bit], 0
    jne .done
    mov eax, 0x80000000
    cpuid
    cmp eax, 0x80000001
    jb .done
    mov eax, 0x80000001
    cpuid
    bt edx, 29                      ; long mode
    jnc .done
    mov dword [kernel_lba], BOOT_VOLUME_START + 1 + KERNEL32_SECTORS
    mov word [kernel_sectors], KERNEL64_SECTORS
.done:
    ret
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


; The kernel to load: the 32-bit one unless choose_kernel says else.
kernel_lba:     dd BOOT_VOLUME_START + 1
kernel_sectors: dw KERNEL32_SECTORS


; ================================================================
; Pad Stage 2 to exactly STAGE2_SECTORS.
; NASM fails with "TIMES value is negative" if Stage 2 outgrows it.
; ================================================================

times (STAGE2_SECTORS * 512) - ($ - $$) - 1 db 0

; A setting, for tests: any other value makes BIOS startup use the
; 32-bit kernel. It is byte 2559 of os.bin (tools/qemu-test.sh).
force_32bit: db 0
