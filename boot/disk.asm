
bits 16

%include "memory.inc"

; 64 sectors = 32 KiB per BIOS read
%define DISK_CHUNK_SECTORS 64

; ================================================================
; Load kernel from disk using BIOS INT 13h Extensions (LBA / EDD)
; ================================================================

disk_load_kernel:
    mov dl, [BOOT_DRIVE_ADDRESS]

    ; ------------------------------------------------------------
    ; Check BIOS INT 13h Extensions support
    ; AH = 41h
    ; BX = 55AAh
    ; ------------------------------------------------------------

    mov ah, 0x41
    mov bx, 0x55AA
    int 0x13

    jc disk_fail

    cmp bx, 0xAA55
    jne disk_fail

    test cx, 0x0001
    jz disk_fail

    ; ------------------------------------------------------------
    ; Read the kernel in chunks of up to DISK_CHUNK_SECTORS.
    ;
    ; Each chunk is 32 KiB and starts at a 32 KiB-aligned physical
    ; address, so no single read crosses a 64 KiB boundary (some
    ; BIOSes cannot DMA across one).
    ; ------------------------------------------------------------

    mov word [kernel_sectors_left], KERNEL_SECTORS
    mov dword [kernel_next_lba], KERNEL_START_SECTOR - 1
    mov word [kernel_next_segment], KERNEL_LOAD_SEGMENT

.read_chunk:
    mov ax, [kernel_sectors_left]
    test ax, ax
    jz .done

    cmp ax, DISK_CHUNK_SECTORS
    jbe .count_ok
    mov ax, DISK_CHUNK_SECTORS

.count_ok:
    mov [kernel_chunk_sectors], ax

    mov [disk_address_packet + 2], ax
    mov word [disk_address_packet + 4], 0x0000
    mov bx, [kernel_next_segment]
    mov [disk_address_packet + 6], bx

    mov eax, [kernel_next_lba]
    mov [disk_address_packet + 8], eax
    mov dword [disk_address_packet + 12], 0

    mov dl, [BOOT_DRIVE_ADDRESS]
    mov si, disk_address_packet
    mov ah, 0x42
    int 0x13

    jc disk_fail

    ; Advance by the number of sectors requested.
    ; (The BIOS may overwrite the count in the packet.)
    movzx eax, word [kernel_chunk_sectors]

    sub [kernel_sectors_left], ax
    add [kernel_next_lba], eax

    shl ax, 5                       ; sectors * 512 / 16 = segment step
    add [kernel_next_segment], ax

    jmp .read_chunk

.done:
    ret


; ================================================================
; Kernel load state
; ================================================================

kernel_sectors_left:  dw 0
kernel_chunk_sectors: dw 0
kernel_next_segment:  dw 0

align 4
kernel_next_lba:      dd 0


; ================================================================
; Disk Address Packet
; ================================================================

align 4

disk_address_packet:
    db 0x10
    db 0x00
    dw 0
    dw 0
    dw 0
    dq 0


; ================================================================
; Disk failure
; ================================================================

disk_fail:
    cli

.hang:
    hlt
    jmp .hang
