
bits 16

%include "memory.inc"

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
    ; First read: 127 sectors
    ; Destination: 1000:0000 (physical 0x10000)
    ; ------------------------------------------------------------

    mov word [disk_address_packet + 2], 127
    mov word [disk_address_packet + 4], 0x0000
    mov word [disk_address_packet + 6], KERNEL_LOAD_SEGMENT

    mov dword [disk_address_packet + 8], KERNEL_START_SECTOR - 1
    mov dword [disk_address_packet + 12], 0

    mov dl, [BOOT_DRIVE_ADDRESS]
    mov si, disk_address_packet
    mov ah, 0x42
    int 0x13

    jc disk_fail

    ; ------------------------------------------------------------
    ; Second read: 1 sector
    ; Destination: 1FE0:0000 (physical 0x1FE00)
    ; ------------------------------------------------------------

    mov word [disk_address_packet + 2], 1
    mov word [disk_address_packet + 4], 0x0000
    mov word [disk_address_packet + 6], 0x1FE0

    mov dword [disk_address_packet + 8], KERNEL_START_SECTOR - 1 + 127
    mov dword [disk_address_packet + 12], 0

    mov dl, [BOOT_DRIVE_ADDRESS]
    mov si, disk_address_packet
    mov ah, 0x42
    int 0x13

    jc disk_fail

    ret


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
