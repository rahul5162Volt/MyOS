[org 0x7C00]

bits 16

%include "memory.inc"
%include "layout.inc"

%ifndef STAGE2_SECTORS
%define STAGE2_SECTORS 4
%endif

; Some BIOSes treat a USB stick like a floppy and write a disk
; description over bytes 3 to 61, so no code may live there.
    jmp short start
    nop
    times 62-($-$$) db 0

start:

    cli

    mov ax,0x0000
    mov ds,ax
    mov ss,ax
    mov sp,REAL_MODE_STACK

    ; BIOS USB drivers need interrupts.
    sti

    mov [BOOT_DRIVE],dl


    mov si,msg
    call print


; Load stage2

    mov ax,0x0800
    mov es,ax

    xor bx,bx


    mov dl,[BOOT_DRIVE]

    mov ah,0x02
    mov al,STAGE2_SECTORS

    mov ch,0
    mov cl,2
    mov dh,0


    int 0x13

    jc disk_error

    mov dl,[BOOT_DRIVE]
    mov [BOOT_DRIVE_ADDRESS], dl

    jmp 0x0800:0x0000



disk_error:

    mov si,error
    call print


hang:

    jmp hang



print:

    mov ah,0x0E


.loop:

    lodsb

    cmp al,0
    je .done

    int 0x10

    jmp .loop


.done:

    ret



BOOT_DRIVE:

db 0


msg:

db "Loading Stage2...",13,10,0


error:

db "Disk Error",0




; Partition table: the volume with the programs.
times 446-($-$$) db 0

db 0x80, 0, 0, 0                        ; active (some BIOSes want one), CHS unused
db 0x01, 0, 0, 0                        ; FAT12
dd BOOT_VOLUME_START, BOOT_VOLUME_SECTORS

times 510-($-$$) db 0

dw 0xAA55
