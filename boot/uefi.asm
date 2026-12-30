; ================================================================
; MyOS UEFI loader: \EFI\BOOT\BOOTX64.EFI
;
; The same job as stage 2, for 64-bit UEFI PCs: copy the boot volume
; and the kernel to their places, pass on the screen, memory map and
; ACPI pointer, and enter the kernel. An image with both kernels (KERNEL64)
; always starts the 64-bit one, still in long mode; an image with only the
; 32-bit one enters it in protected mode. Secure Boot must be off.
;
; NASM writes the PE headers itself, so the build needs no new tools.
; The loader is a file on the boot volume; the kernels are in that
; volume's reserved sectors (see boot_volume.inc).
; ================================================================

%include "memory.inc"
%include "layout.inc"

bits 64
default rel

%define PAGE              0x1000
%define IMAGE_BASE        0x10000000
%define TEXT_RVA          0x1000
%define DATA_RVA          0x2000
%define DATA_VSIZE        0x8000
%define IMAGE_SIZE        (DATA_RVA + DATA_VSIZE)

; Where things are in the running image, for RIP-relative addressing.
section headers start=0 vstart=0
section .text start=TEXT_RVA vstart=TEXT_RVA
section .data start=DATA_RVA vstart=DATA_RVA

; ---- headers ----------------------------------------------------
section headers
    dw "MZ"
    times 0x3C - ($ - $$) db 0
    dd pe_header
pe_header:
    dd "PE"
    dw 0x8664                           ; x86-64
    dw 2                                ; sections
    dd 0, 0, 0
    dw optional_end - optional_header
    dw 0x0222                           ; executable, large addresses
optional_header:
    dw 0x020B                           ; PE32+
    db 0, 0
    dd PAGE, PAGE, 0
    dd efi_main
    dd TEXT_RVA
    dq IMAGE_BASE
    dd PAGE, PAGE                       ; section and file alignment
    dw 0, 0, 0, 0, 0, 0
    dd 0
    dd IMAGE_SIZE
    dd PAGE                             ; size of headers
    dd 0
    dw 10                               ; EFI application
    dw 0
    dq 0x10000, 0x10000, 0x10000, 0
    dd 0
    dd 6                                ; data directories, all empty
    times 6 dq 0                        ; (no relocations are needed)
optional_end:
    db ".text", 0, 0, 0
    dd PAGE, TEXT_RVA, PAGE, TEXT_RVA
    dd 0, 0
    dw 0, 0
    dd 0x60000020                       ; code, execute, read
    db ".data", 0, 0, 0
    dd DATA_VSIZE, DATA_RVA, PAGE, DATA_RVA
    dd 0, 0
    dw 0, 0
    dd 0xC0000040                       ; data, read, write
    times PAGE - ($ - $$) db 0

; ---- UEFI -------------------------------------------------------
%define ST_CONOUT               0x40
%define ST_BOOT_SERVICES        0x60
%define ST_TABLE_COUNT          0x68
%define ST_TABLES               0x70
%define CONOUT_OUTPUT_STRING    0x08
%define BS_ALLOCATE_PAGES       0x28
%define BS_GET_MEMORY_MAP       0x38
%define BS_HANDLE_PROTOCOL      0x98
%define BS_EXIT_BOOT_SERVICES   0xE8
%define BS_STALL                0xF8
%define BS_LOCATE_PROTOCOL      0x140
%define LOADED_IMAGE_DEVICE     0x18
%define BLOCK_IO_MEDIA          0x08
%define BLOCK_IO_READ           0x18
%define GOP_QUERY_MODE          0x00
%define GOP_SET_MODE            0x08
%define GOP_MODE                0x18
%define PIXEL_BGRX              1

%define ALLOCATE_MAX_ADDRESS    1
%define LOADER_CODE             1
%define LOADER_DATA             2

%define SCREEN_WIDTH            1024
%define SCREEN_HEIGHT           768

%define VOLUME_BYTES            (BOOT_VOLUME_SECTORS * 512)
; The 32-bit kernel follows the volume's boot sector, the 64-bit one it.
%ifdef KERNEL64
%define KERNEL_VOLUME_OFFSET    ((1 + KERNEL32_SECTORS) * 512)
%else
%define KERNEL_VOLUME_OFFSET    512
%endif
%define KERNEL_BYTES            (KERNEL_MEMORY_LIMIT - KERNEL_LOAD_ADDRESS)
%define MYOS_SERIAL             0x4D594F53

; Low memory the kernel reads: video info to the memory map's count.
%define INFO_BASE               VIDEO_INFO_ADDRESS
%define INFO_BYTES              0x2000
%define INFO(address)           ((address) - INFO_BASE)

; The block that leaves the firmware: code, then the low memory above.
; For the 64-bit kernel, identity page tables of 4 GiB follow.
%ifdef KERNEL64
%define TRAMPOLINE_PAGES        9
%define TABLES                  (3 * PAGE)    ; PML4, PDPT, 4 directories
%else
%define TRAMPOLINE_PAGES        3
%endif
%define MAP_CAPACITY            0x6000
%define JOBS                    0x800

; call a function pointer; the stack stays aligned with shadow space
%macro efi 1
    call qword %1
%endmacro

section .text
efi_main:                               ; rcx = image, rdx = system table
    push rbx
    push rsi
    push rdi
    push rbp
    push r12
    push r13
    push r14
    push r15
    sub rsp, 0x48                       ; shadow space and a 5th argument
    mov [image_handle], rcx
    mov [system_table], rdx
    mov rax, [rdx + ST_BOOT_SERVICES]
    mov [boot_services], rax
    cld

; ---- the volume this loader came from ---------------------------
    mov rax, [boot_services]
    mov rcx, [image_handle]
    lea rdx, [guid_loaded_image]
    lea r8, [loaded_image]
    efi [rax + BS_HANDLE_PROTOCOL]
    lea rsi, [msg_volume]
    test rax, rax
    jnz fail

    mov rax, [boot_services]
    mov rcx, [loaded_image]
    mov rcx, [rcx + LOADED_IMAGE_DEVICE]
    lea rdx, [guid_block_io]
    lea r8, [block_io]
    efi [rax + BS_HANDLE_PROTOCOL]
    test rax, rax
    jnz fail

    mov eax, 0xFFFFFFFF                 ; highest address allowed
    mov [volume], rax
    mov rax, [boot_services]
    mov ecx, ALLOCATE_MAX_ADDRESS
    mov edx, LOADER_DATA
    mov r8d, VOLUME_BYTES / PAGE + 1
    lea r9, [volume]
    efi [rax + BS_ALLOCATE_PAGES]
    lea rsi, [msg_memory]
    test rax, rax
    jnz fail

    mov rcx, [block_io]
    mov rax, [rcx + BLOCK_IO_MEDIA]
    lea rsi, [msg_volume]
    cmp dword [rax + 12], 512           ; block size
    jne fail
    mov edx, [rax]                      ; media id
    mov rax, [volume]
    mov [rsp + 0x20], rax
    xor r8d, r8d                        ; first block
    mov r9d, VOLUME_BYTES
    efi [rcx + BLOCK_IO_READ]
    test rax, rax
    jnz fail
    mov rax, [volume]
    cmp dword [rax + 39], MYOS_SERIAL
    jne fail

    mov eax, 0xFFFFFFFF
    mov [trampoline], rax
    mov rax, [boot_services]
    mov ecx, ALLOCATE_MAX_ADDRESS
    mov edx, LOADER_CODE
    mov r8d, TRAMPOLINE_PAGES
    lea r9, [trampoline]
    efi [rax + BS_ALLOCATE_PAGES]
    lea rsi, [msg_memory]
    test rax, rax
    jnz fail
    ; Neither block may lie where something is copied to.
    cmp qword [trampoline], 0x200000
    jb fail
    cmp qword [volume], 0x200000
    jb fail

    mov rdi, [trampoline]
    xor eax, eax
    mov ecx, TRAMPOLINE_PAGES * PAGE
    rep stosb

; ---- ACPI root pointer ------------------------------------------
    lea rsi, [guid_acpi1]
    call find_table
    test rax, rax
    jnz .have_rsdp
    lea rsi, [guid_acpi2]
    call find_table
.have_rsdp:
    mov rdi, [trampoline]
    add rdi, PAGE                       ; the copy of low memory
    mov rdx, 0xFFFFFFFF
    cmp rax, rdx
    ja .no_rsdp                         ; above 4 GiB: unreachable
    mov [rdi + INFO(BOOT_RSDP_ADDRESS)], eax
.no_rsdp:
    mov dword [rdi + INFO(BOOT_FIRMWARE_ADDRESS)], BOOT_FIRMWARE_UEFI
    mov dword [rdi + INFO(BOOT_VOLUME_INFO_ADDRESS)], BOOT_VOLUME_SECTORS

; ---- screen -----------------------------------------------------
; 1024x768 if the firmware has it, else the smallest larger mode,
; with the 1024x768 picture in its middle.
    mov rax, [boot_services]
    lea rcx, [guid_gop]
    xor edx, edx
    lea r8, [gop]
    efi [rax + BS_LOCATE_PROTOCOL]
    lea rsi, [msg_screen]
    test rax, rax
    jnz fail

    xor ebx, ebx                        ; mode number
    mov r12d, -1                        ; best mode
    mov r13d, -1                        ; its pixel count
.next_mode:
    mov rcx, [gop]
    mov rax, [rcx + GOP_MODE]
    cmp ebx, [rax]                      ; MaxMode
    jae .modes_done
    mov edx, ebx
    lea r8, [mode_info_size]
    lea r9, [mode_info]
    efi [rcx + GOP_QUERY_MODE]
    test rax, rax
    jnz .skip_mode
    mov rax, [mode_info]
    cmp dword [rax + 12], PIXEL_BGRX
    jne .skip_mode
    cmp dword [rax + 4], SCREEN_WIDTH
    jb .skip_mode
    cmp dword [rax + 8], SCREEN_HEIGHT
    jb .skip_mode
    cmp dword [rax + 32], 0x3FFF        ; the pitch must fit 16 bits
    ja .skip_mode
    mov ecx, [rax + 4]
    imul ecx, [rax + 8]
    cmp ecx, r13d
    jae .skip_mode
    mov r12d, ebx
    mov r13d, ecx
.skip_mode:
    inc ebx
    jmp .next_mode
.modes_done:
    lea rsi, [msg_screen]
    cmp r12d, -1
    je fail

    mov rcx, [gop]
    mov edx, r12d
    efi [rcx + GOP_SET_MODE]            ; also clears the screen
    test rax, rax
    jnz fail

    mov rcx, [gop]
    mov rcx, [rcx + GOP_MODE]
    mov r8, [rcx + 8]                   ; mode info
    mov r9, [rcx + 24]                  ; framebuffer
    mov eax, [r8 + 32]                  ; pixels per line
    shl eax, 2
    mov rdi, [trampoline]
    add rdi, PAGE
    mov [rdi], ax                       ; pitch
    mov word [rdi + 2], SCREEN_WIDTH
    mov word [rdi + 4], SCREEN_HEIGHT
    mov byte [rdi + 6], 32
    mov edx, [r8 + 8]
    sub edx, SCREEN_HEIGHT
    shr edx, 1
    imul edx, eax                       ; rows above the picture
    mov eax, [r8 + 4]
    sub eax, SCREEN_WIDTH
    shr eax, 1
    lea edx, [rdx + rax * 4]
    add r9, rdx
    mov rax, 0xFF000000                 ; all of it must be below 4 GiB
    cmp r9, rax
    ja fail
    mov [rdi + 8], r9d

; ---- copy jobs and the trampoline's code ------------------------
    lea rsi, [trampoline_start]
    mov rdi, [trampoline]
    mov ecx, trampoline_end - trampoline_start
    rep movsb

    mov rdi, [trampoline]
    lea rax, [rdi + gdt - trampoline_start]
    mov [rdi + gdt_pointer - trampoline_start + 2], rax

    mov rax, [volume]
    mov dword [rdi + JOBS], eax
    mov dword [rdi + JOBS + 4], BOOT_VOLUME_MEMORY
    mov dword [rdi + JOBS + 8], VOLUME_BYTES
    add eax, KERNEL_VOLUME_OFFSET
    mov dword [rdi + JOBS + 12], eax
    mov dword [rdi + JOBS + 16], KERNEL_LOAD_ADDRESS
    mov dword [rdi + JOBS + 20], KERNEL_BYTES
    lea eax, [rdi + PAGE]
    mov dword [rdi + JOBS + 24], eax
    mov dword [rdi + JOBS + 28], INFO_BASE
    mov dword [rdi + JOBS + 32], INFO_BYTES

%ifdef KERNEL64
; The firmware's page tables may lie where something is copied to.
    mov rdi, [trampoline]
    add rdi, TABLES
    lea rax, [rdi + PAGE + 3]           ; present, writable
    mov [rdi], rax                      ; PML4 -> PDPT
    lea rax, [rdi + 2 * PAGE + 3]
    mov ecx, 4
.pdpt:
    mov [rdi + PAGE], rax
    add rax, PAGE
    add rdi, 8
    loop .pdpt
    mov rdi, [trampoline]
    add rdi, TABLES + 2 * PAGE
    mov eax, 0x83                       ; a 2 MiB page
    mov ecx, 2048
.pages:
    mov [rdi], rax
    add rax, 0x200000
    add rdi, 8
    loop .pages
%endif

; ---- leave the firmware -----------------------------------------
    mov r15d, 2                         ; the map may change once
.get_map:
    mov qword [map_size], MAP_CAPACITY
    mov rax, [boot_services]
    lea rcx, [map_size]
    lea rdx, [map]
    lea r8, [map_key]
    lea r9, [descriptor_size]
    lea r10, [descriptor_version]
    mov [rsp + 0x20], r10
    efi [rax + BS_GET_MEMORY_MAP]
    lea rsi, [msg_memory]
    test rax, rax
    jnz fail

    ; Everything that is copied to must be free RAM.
    mov r8d, INFO_BASE
    mov r9d, INFO_BASE + INFO_BYTES
    call check_usable
    mov r8d, KERNEL_LOAD_ADDRESS
    mov r9d, PROTECTED_MODE_STACK
    call check_usable
    mov r8d, BOOT_VOLUME_MEMORY
    mov r9d, BOOT_VOLUME_MEMORY + VOLUME_BYTES
    call check_usable

    mov rax, [boot_services]
    mov rcx, [image_handle]
    mov rdx, [map_key]
    efi [rax + BS_EXIT_BOOT_SERVICES]
    test rax, rax
    jz .exited
    dec r15d
    jnz .get_map
    lea rsi, [msg_exit]
    jmp fail

.exited:
    cli
    call write_memory_map
    mov rbx, [trampoline]
    jmp rbx

; ---- helpers ----------------------------------------------------
; rsi = GUID; returns the configuration table's address, or 0.
find_table:
    mov rdx, [system_table]
    mov rcx, [rdx + ST_TABLE_COUNT]
    mov rdx, [rdx + ST_TABLES]
.next:
    test rcx, rcx
    jz .none
    mov rax, [rsi]
    cmp rax, [rdx]
    jne .skip
    mov rax, [rsi + 8]
    cmp rax, [rdx + 8]
    jne .skip
    mov rax, [rdx + 16]
    ret
.skip:
    add rdx, 24
    dec rcx
    jmp .next
.none:
    xor eax, eax
    ret

; eax = UEFI memory type; ZF set if the kernel may use such memory:
; loader, boot services and conventional memory.
is_usable:
    cmp eax, 7
    je .done
    cmp eax, 1
    jb .done                            ; type 0: ZF is clear
    cmp eax, 4
    ja .done
    cmp eax, eax
.done:
    ret

; Fails unless [r8, r9) is all usable memory.
check_usable:
    lea rsi, [map]
    mov rdi, rsi
    add rdi, [map_size]
.next:
    cmp rsi, rdi
    jae .missing
    mov eax, [rsi]
    call is_usable
    jne .skip
    mov rax, [rsi + 8]                  ; start
    cmp r8, rax
    jb .skip
    mov rdx, [rsi + 24]                 ; pages
    shl rdx, 12
    add rdx, rax
    cmp r8, rdx
    jae .skip
    mov r8, rdx
    cmp r8, r9
    jb check_usable
    ret
.skip:
    add rsi, [descriptor_size]
    jmp .next
.missing:
    add rsp, 8
    lea rsi, [msg_low_memory]
    jmp fail

; The map as BIOS E820 entries (base, length, type, attributes).
; Reserved memory is left out: the kernel only frees what is listed
; as usable. Neighbors of one type become one entry.
write_memory_map:
    mov rdi, [trampoline]
    add rdi, PAGE + INFO(MEMORY_MAP_ADDRESS)
    mov r8, rdi                         ; first entry
    xor r9d, r9d                        ; entry count
    lea rsi, [map]
    mov rbx, rsi
    add rbx, [map_size]
.next:
    cmp rsi, rbx
    jae .done
    mov eax, [rsi]
    mov r10d, 1                         ; usable
    call is_usable
    je .keep
    mov r10d, 3                         ; ACPI tables
    cmp eax, 9
    je .keep
    mov r10d, 4                         ; ACPI NVS
    cmp eax, 10
    jne .skip
.keep:
    mov rax, [rsi + 8]
    mov rdx, [rsi + 24]
    shl rdx, 12
    test r9d, r9d
    jz .append
    cmp [rdi - 24 + 16], r10d
    jne .append
    mov rcx, [rdi - 24]
    add rcx, [rdi - 24 + 8]
    cmp rcx, rax
    jne .append
    add [rdi - 24 + 8], rdx
    jmp .skip
.append:
    cmp r9d, MEMORY_MAP_MAX_ENTRIES
    jae .skip
    mov [rdi], rax
    mov [rdi + 8], rdx
    mov [rdi + 16], r10d
    mov dword [rdi + 20], 1
    add rdi, 24
    inc r9d
.skip:
    add rsi, [descriptor_size]
    jmp .next
.done:
    mov rdi, [trampoline]
    mov [rdi + PAGE + INFO(MEMORY_MAP_COUNT_ADDRESS)], r9w
    ret

; rsi = UTF-16 message. Shows it, waits and returns to the firmware.
fail:
    mov rcx, [system_table]
    mov rcx, [rcx + ST_CONOUT]
    mov rdx, rsi
    efi [rcx + CONOUT_OUTPUT_STRING]
    mov rax, [boot_services]
    mov ecx, 10000000                   ; 10 s, in microseconds
    efi [rax + BS_STALL]
    mov eax, 1
    add rsp, 0x48
    pop r15
    pop r14
    pop r13
    pop r12
    pop rbp
    pop rdi
    pop rsi
    pop rbx
    ret

; ---- into the kernel --------------------------------------------
; Runs from its own block, rbx = that block, interrupts off.
trampoline_start:
    lgdt [gdt_pointer]
%ifdef KERNEL64
    ; With five-level paging these tables don't fit: go through 32-bit.
    mov rax, cr4
    bt rax, 12
    jc .leave_long_mode

    mov eax, 0x20                       ; PAE only, no global pages
    mov cr4, rax
    lea rax, [rbx + TABLES]
    mov cr3, rax

    mov eax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax

    cld
    lea rbp, [rbx + JOBS]
    mov edx, 3
.copy64:
    mov esi, [rbp]
    mov edi, [rbp + 4]
    mov ecx, [rbp + 8]
    rep movsb
    add rbp, 12
    dec edx
    jnz .copy64

    mov esp, PROTECTED_MODE_STACK
    lea rax, [abs KERNEL_LOAD_ADDRESS + KERNEL_ENTRY64_OFFSET]
    push 0x18                           ; 64-bit code
    push rax
    o64 retf

.leave_long_mode:
%endif
    lea rax, [trampoline_32]
    push 0x08
    push rax
    o64 retf

bits 32
trampoline_32:
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax

    mov eax, cr0
    and eax, 0x7FFFFFFF                 ; paging off
    mov cr0, eax
    mov ecx, 0xC0000080                 ; EFER: long mode off
    rdmsr
    and eax, ~0x100
    wrmsr
    xor eax, eax
    mov cr4, eax
    mov eax, 0x00000011                 ; protected mode, as after BIOS
    mov cr0, eax

    cld
    lea ebp, [ebx + JOBS]
    mov edx, 3
.copy:
    mov esi, [ebp]
    mov edi, [ebp + 4]
    mov ecx, [ebp + 8]
    rep movsb
    add ebp, 12
    dec edx
    jnz .copy

    mov esp, PROTECTED_MODE_STACK
    mov eax, KERNEL_LOAD_ADDRESS
    jmp eax

align 8
gdt:
    dq 0
    dq 0x00CF9A000000FFFF               ; 32-bit code
    dq 0x00CF92000000FFFF               ; data
    dq 0x00AF9A000000FFFF               ; 64-bit code
gdt_pointer:
    dw 4 * 8 - 1
    dq 0                                ; filled in at run time
trampoline_end:
bits 64

times PAGE - ($ - $$) db 0

; ---- data -------------------------------------------------------
section .data

%macro guid 4-11
    dd %1
    dw %2, %3
    db %4, %5, %6, %7, %8, %9, %10, %11
%endmacro

guid_loaded_image: guid 0x5B1B31A1, 0x9562, 0x11D2, 0x8E,0x3F,0x00,0xA0,0xC9,0x69,0x72,0x3B
guid_block_io:     guid 0x964E5B21, 0x6459, 0x11D2, 0x8E,0x39,0x00,0xA0,0xC9,0x69,0x72,0x3B
guid_gop:          guid 0x9042A9DE, 0x23DC, 0x4A38, 0x96,0xFB,0x7A,0xDE,0xD0,0x80,0x51,0x6A
guid_acpi1:        guid 0xEB9D2D30, 0x2D88, 0x11D3, 0x9A,0x16,0x00,0x90,0x27,0x3F,0xC1,0x4D
guid_acpi2:        guid 0x8868E871, 0xE4F1, 0x11D3, 0xBC,0x22,0x00,0x80,0xC7,0x3C,0x88,0x81

%macro message 2
%1: dw __utf16__(%2), 13, 10, 0
%endmacro

message msg_volume,     "MyOS: cannot read the boot volume"
message msg_memory,     "MyOS: not enough memory"
message msg_low_memory, "MyOS: the firmware uses memory MyOS needs"
message msg_screen,     "MyOS: no usable 1024x768 or larger screen mode"
message msg_exit,       "MyOS: the firmware would not let go"

align 8
data_initialized_end:

; Zeroed by the firmware: beyond what the file holds.
%assign off 0
%macro reserve 2
    %1 equ data_initialized_end + off
    %assign off off + %2
%endmacro

reserve image_handle, 8
reserve system_table, 8
reserve boot_services, 8
reserve loaded_image, 8
reserve block_io, 8
reserve volume, 8
reserve trampoline, 8
reserve gop, 8
reserve mode_info_size, 8
reserve mode_info, 8
reserve map_size, 8
reserve map_key, 8
reserve descriptor_size, 8
reserve descriptor_version, 8
reserve map, MAP_CAPACITY

times PAGE - ($ - $$) db 0
