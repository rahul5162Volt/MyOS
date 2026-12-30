# --------------------------------------------------
# The 32-bit kernel: its processor code and flags
# --------------------------------------------------

set(MYOS_ARCH_DIR ${CMAKE_SOURCE_DIR}/kernel/arch/i386)

set(MYOS_ARCH_TRIPLE i686-elf)
set(MYOS_ARCH_NASM_FORMAT elf32)

set(MYOS_ARCH_C_FLAGS -m32)
set(MYOS_ARCH_LINK_FLAGS -Wl,-m,elf_i386)

# libgcc provides helpers GCC may call for operations the CPU lacks
# (e.g. 64-bit division). It has no OS dependencies.
set(MYOS_ARCH_LIBRARIES gcc)
set(MYOS_BOOT_DEFINES)

# First in the image: stage 2 jumps to it.
set(MYOS_ARCH_ENTRY ${MYOS_ARCH_DIR}/kernel_entry.asm)
set(MYOS_ARCH_LINKER_SCRIPT ${MYOS_ARCH_DIR}/linker.ld)

set(MYOS_ARCH_SOURCES
    ${MYOS_ARCH_DIR}/arch_test.asm
    ${MYOS_ARCH_DIR}/frame_test.c
    ${MYOS_ARCH_DIR}/context.c
    ${MYOS_ARCH_DIR}/exception_report.c
    ${MYOS_ARCH_DIR}/fpu.c
    ${MYOS_ARCH_DIR}/frame.c
    ${MYOS_ARCH_DIR}/gdt.c
    ${MYOS_ARCH_DIR}/gdt_flush.asm
    ${MYOS_ARCH_DIR}/idt.c
    ${MYOS_ARCH_DIR}/isr.asm
    ${MYOS_ARCH_DIR}/paging.c
    ${MYOS_ARCH_DIR}/switch.asm
    ${MYOS_ARCH_DIR}/usermode.asm
)

# How its own programs are built (cmake/user.cmake).
set(MYOS_USER_C_FLAGS -m32)
set(MYOS_USER_LINK_FLAGS -Wl,-m,elf_i386)
set(MYOS_USER_CRT0 ${CMAKE_SOURCE_DIR}/user/crt0.asm)
