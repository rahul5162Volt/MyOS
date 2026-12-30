# --------------------------------------------------
# Bootloader
# --------------------------------------------------

set(BOOT_BIN ${MYOS_BUILD}/boot.bin)

add_custom_command(
    OUTPUT ${BOOT_BIN}

    COMMAND nasm
        -D STAGE2_SECTORS=${STAGE2_SECTORS}
        -I${MYOS_ROOT}/boot/
        -f bin
        ${MYOS_ROOT}/boot/boot.asm
        -o ${BOOT_BIN}

    DEPENDS
        ${MYOS_ROOT}/boot/boot.asm
        ${MYOS_ROOT}/boot/memory.inc
        ${MYOS_ROOT}/boot/layout.inc

    COMMENT "Building bootloader..."
)

add_custom_target(
    bootloader
    DEPENDS ${BOOT_BIN}
)

# --------------------------------------------------
# Stage 2
#
# Built after the kernels: the number of sectors to
# load is taken from the size of each kernel.bin.
# NASM pads Stage 2 to STAGE2_SECTORS and fails if it
# no longer fits.
# --------------------------------------------------

set(STAGE2_BIN ${MYOS_BUILD}/stage2.bin)

if(MYOS_ARCH STREQUAL "i386")
    set(STAGE2_KERNELS -DKERNEL32=${KERNEL_BIN})
    set(STAGE2_KERNEL_FILES ${KERNEL_BIN})
else()
    set(STAGE2_KERNELS -DKERNEL32=${I386_KERNEL} -DKERNEL64=${KERNEL_BIN})
    set(STAGE2_KERNEL_FILES ${I386_KERNEL} ${KERNEL_BIN})
endif()

add_custom_command(
    OUTPUT ${STAGE2_BIN}

    COMMAND ${CMAKE_COMMAND}
            ${STAGE2_KERNELS}
            -DOUTPUT=${STAGE2_BIN}
            -DSOURCE=${MYOS_ROOT}/boot/stage2.asm
            -DINCLUDE_DIR=${MYOS_ROOT}/boot
            -DSTAGE2_SECTORS=${STAGE2_SECTORS}
            -DBOOT_DEFINES=${MYOS_BOOT_DEFINES}
            -P ${MYOS_ROOT}/cmake/build_stage2.cmake

    DEPENDS
        ${STAGE2_KERNEL_FILES}
        ${MYOS_ROOT}/cmake/build_stage2.cmake
        ${MYOS_ROOT}/boot/stage2.asm
        ${MYOS_ROOT}/boot/disk.asm
        ${MYOS_ROOT}/boot/vbe.asm
        ${MYOS_ROOT}/boot/memory_map.asm
        ${MYOS_ROOT}/boot/memory.inc
        ${MYOS_ROOT}/boot/vbe.inc
        ${MYOS_ROOT}/boot/layout.inc
        ${MYOS_ROOT}/boot/print.asm

    COMMENT "Building Stage 2..."
)

add_custom_target(
    stage2
    DEPENDS ${STAGE2_BIN}
)
