cmake_minimum_required(VERSION 4.0)

project(MyOS NONE)

# --------------------------------------------------
# Tools
# --------------------------------------------------

set(CMAKE_C_COMPILER i686-elf-gcc)
set(CMAKE_ASM_NASM_COMPILER nasm)
set(CMAKE_ASM_NASM_OBJECT_FORMAT elf32)

enable_language(C)
enable_language(ASM_NASM)

# --------------------------------------------------
# Paths
# --------------------------------------------------

set(MYOS_ROOT ${CMAKE_SOURCE_DIR})
set(MYOS_BUILD ${CMAKE_BINARY_DIR})

# --------------------------------------------------
# Kernel configuration
# --------------------------------------------------

# Stage 2 size is fixed; the kernel sector count is
# computed from kernel.bin at build time (see cmake/boot.cmake).
set(STAGE2_SECTORS 4)

# Which processor the kernel is built for: a folder in kernel/arch.
set(MYOS_ARCH i386)
include(${CMAKE_SOURCE_DIR}/cmake/arch-${MYOS_ARCH}.cmake)

# --------------------------------------------------
# C compiler flags shared by the kernel and apps
# --------------------------------------------------

set(MYOS_C_FLAGS
    -std=gnu11
    -O2
    -Wall
    -Wextra
)

# --------------------------------------------------
# Include directories
# --------------------------------------------------

include_directories(
    ${MYOS_ROOT}/user
    ${MYOS_ROOT}/drivers/acpi
    ${MYOS_ROOT}/drivers/disk
    ${MYOS_ROOT}/drivers/input
    ${MYOS_ROOT}/drivers/pci
    ${MYOS_ROOT}/drivers/rtc
    ${MYOS_ROOT}/drivers/serial
    ${MYOS_ROOT}/drivers/usb
    ${MYOS_ROOT}/drivers/video

    ${MYOS_ROOT}/fs

    ${MYOS_ROOT}/kernel
    ${MYOS_ROOT}/kernel/arch
    ${MYOS_ROOT}/kernel/arch/${MYOS_ARCH}
    ${MYOS_ROOT}/kernel/cpu
    ${MYOS_ROOT}/kernel/memory
    ${MYOS_ROOT}/kernel/memory/heap
    ${MYOS_ROOT}/kernel/lib
    ${MYOS_ROOT}/kernel/log

    ${MYOS_ROOT}/gui
    ${MYOS_ROOT}/gui/font

    ${MYOS_ROOT}/os
    ${MYOS_ROOT}/apps
)

# --------------------------------------------------
# Build modules
# --------------------------------------------------

include(${MYOS_ROOT}/cmake/drivers.cmake)
include(${MYOS_ROOT}/cmake/gui.cmake)
include(${MYOS_ROOT}/cmake/os.cmake)
include(${MYOS_ROOT}/cmake/kernel.cmake)
include(${MYOS_ROOT}/cmake/boot.cmake)
include(${MYOS_ROOT}/cmake/apps.cmake)
include(${MYOS_ROOT}/cmake/user.cmake)

# --------------------------------------------------
# OS image
# --------------------------------------------------

set(OS_IMAGE ${MYOS_BUILD}/os.bin)

add_custom_command(
    OUTPUT ${OS_IMAGE}

    COMMAND ${CMAKE_COMMAND}
            -DBUILD_DIR=${MYOS_BUILD}
            -DSOURCE_DIR=${MYOS_ROOT}
            -DOUTPUT=${OS_IMAGE}
            -P ${MYOS_ROOT}/cmake/build_image.cmake

    DEPENDS
        ${BOOT_BIN}
        ${STAGE2_BIN}
        ${KERNEL_BIN}
        ${MYOS_ROOT}/boot/image.asm
        ${MYOS_ROOT}/boot/boot_volume.inc
        ${MYOS_ROOT}/boot/layout.inc
        ${MYOS_ROOT}/boot/memory.inc
        ${MYOS_ROOT}/boot/uefi.asm
        ${MYOS_ROOT}/cmake/build_image.cmake
        menu.elf
        sh.elf
        edit.elf
        hello.elf
        display.elf

    COMMENT "Creating OS image..."
)

# Second drive for the disk tests.
set(SCRATCH_IMAGE ${MYOS_BUILD}/scratch.img)

add_custom_command(
    OUTPUT ${SCRATCH_IMAGE}

    COMMAND nasm
            -I${MYOS_BUILD}/
            -f bin
            ${MYOS_ROOT}/tools/scratch_disk.asm
            -o ${SCRATCH_IMAGE}

    DEPENDS
        ${MYOS_ROOT}/tools/scratch_disk.asm
        hello.elf
        display.elf
        libtest.elf
        sh.elf
        menu.elf
        edit.elf

    COMMENT "Creating scratch disk..."
)

add_custom_target(
    os_image
    ALL
    DEPENDS ${OS_IMAGE} ${SCRATCH_IMAGE}
)

add_dependencies(
    os_image
    bootloader
    stage2
    kernel_bin
)