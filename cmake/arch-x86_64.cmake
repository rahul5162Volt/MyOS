# --------------------------------------------------
# The 64-bit kernel: its processor code and flags
# --------------------------------------------------

set(MYOS_ARCH_DIR ${CMAKE_SOURCE_DIR}/kernel/arch/x86_64)
set(MYOS_ARCH_TRIPLE x86_64-elf)
set(MYOS_ARCH_NASM_FORMAT elf64)

# -mcmodel=kernel: linked in the top 2 GiB. No red zone: an interrupt
# would overwrite it.
set(MYOS_ARCH_C_FLAGS -m64 -mcmodel=kernel -mno-red-zone)
set(MYOS_ARCH_LINK_FLAGS -Wl,-m,elf_x86_64 -Wl,-z,max-page-size=0x1000)
set(MYOS_ARCH_LIBRARIES)

# Tells stage 2, the UEFI loader and the disk image which kernel this is.
set(MYOS_BOOT_DEFINES -DKERNEL64)

set(MYOS_ARCH_ENTRY ${MYOS_ARCH_DIR}/kernel_entry.asm)
set(MYOS_ARCH_LINKER_SCRIPT ${MYOS_ARCH_DIR}/linker.ld)

set(MYOS_ARCH_SOURCES
    ${MYOS_ARCH_DIR}/arch_test.asm
    ${MYOS_ARCH_DIR}/context.c
    ${MYOS_ARCH_DIR}/exception_report.c
    ${MYOS_ARCH_DIR}/fpu.c
    ${MYOS_ARCH_DIR}/frame.c
    ${MYOS_ARCH_DIR}/frame_test.c
    ${MYOS_ARCH_DIR}/gdt.c
    ${MYOS_ARCH_DIR}/idt.c
    ${MYOS_ARCH_DIR}/isr.asm
    ${MYOS_ARCH_DIR}/paging.c
    ${MYOS_ARCH_DIR}/switch.asm
    ${MYOS_ARCH_DIR}/usermode.asm
)

# How its own programs are built (cmake/user.cmake). They are linked low,
# so none of the kernel's flags.
set(MYOS_USER_C_FLAGS -m64)
set(MYOS_USER_LINK_FLAGS -Wl,-m,elf_x86_64)
set(MYOS_USER_CRT0 ${CMAKE_SOURCE_DIR}/user/crt0_64.asm)
