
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

    mov ax, [kernel_sectors]
    mov [sectors_left], ax
    mov eax, [kernel_lba]
    mov [next_lba], eax
    mov word [next_segment], KERNEL_LOAD_SEGMENT

.next:
    call disk_read_chunk
    jc disk_fail

    shl ax, 5                       ; sectors * 512 / 16 = segment step
    add [next_segment], ax

    cmp word [sectors_left], 0
    jne .next

    ret


; ================================================================
; Copy the boot disk's FAT volume above 1 MiB, so its programs can
; be read on a PC where the kernel has no driver for the disk (USB).
; Each chunk is read low and moved up by the BIOS (INT 15h AH=87h).
; On failure the size stays 0 and the kernel reads the disk itself.
; ================================================================

disk_load_volume:
    mov dword [BOOT_VOLUME_INFO_ADDRESS], 0
    mov word [sectors_left], BOOT_VOLUME_SECTORS
    mov dword [next_lba], BOOT_VOLUME_START
    mov word [next_segment], BOUNCE_SEGMENT
    mov dword [volume_target], BOOT_VOLUME_MEMORY

.next:
    call disk_read_chunk
    jc .done

    ; The target's base address goes into its descriptor.
    mov ebx, [volume_target]
    mov [move_target + 2], bx
    shr ebx, 16
    mov [move_target + 4], bl
    mov [move_target + 7], bh

    movzx ecx, ax
    shl ecx, 9                      ; bytes
    add [volume_target], ecx
    shr ecx, 1                      ; words

    xor ax, ax
    mov es, ax
    mov si, move_table
    mov ah, 0x87
    int 0x15
    jc .done

    cmp word [sectors_left], 0
    jne .next

    mov dword [BOOT_VOLUME_INFO_ADDRESS], BOOT_VOLUME_SECTORS

.done:
    ret


; ================================================================
; Read the next chunk: up to DISK_CHUNK_SECTORS from [next_lba] to
; [next_segment]:0. Returns AX = sectors read; carry set on failure.
; ================================================================

disk_read_chunk:
    mov ax, [sectors_left]
    cmp ax, DISK_CHUNK_SECTORS
    jbe .count_ok
    mov ax, DISK_CHUNK_SECTORS

.count_ok:
    mov [chunk_sectors], ax

    mov [disk_address_packet + 2], ax
    mov word [disk_address_packet + 4], 0x0000
    mov bx, [next_segment]
    mov [disk_address_packet + 6], bx

    mov eax, [next_lba]
    mov [disk_address_packet + 8], eax
    mov dword [disk_address_packet + 12], 0

    mov dl, [BOOT_DRIVE_ADDRESS]
    mov si, disk_address_packet
    mov ah, 0x42
    int 0x13

    jc .done

    ; Advance by the number of sectors requested.
    ; (The BIOS may overwrite the count in the packet.)
    movzx eax, word [chunk_sectors]

    sub [sectors_left], ax          ; cannot borrow: carry stays clear
    add [next_lba], eax

.done:
    ret


; ================================================================
; Load state
; ================================================================

sectors_left:  dw 0
chunk_sectors: dw 0
next_segment:  dw 0

align 4
next_lba:      dd 0
volume_target: dd 0


; ================================================================
; Descriptor table for INT 15h AH=87h: two entries the BIOS fills,
; the source, the target, and two more it fills.
; ================================================================

align 8

move_table:
    times 2 dq 0
    dw 0xFFFF, (BOUNCE_SEGMENT * 16) & 0xFFFF
    db (BOUNCE_SEGMENT * 16) >> 16, 0x93, 0, 0
move_target:
    dw 0xFFFF, 0
    db 0, 0x93, 0, 0
    times 2 dq 0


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
    mov si, disk_fail_message
    jmp boot_fail

disk_fail_message: db "MyOS: cannot read the boot disk", 13, 10, 0
