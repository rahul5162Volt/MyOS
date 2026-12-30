cmake_minimum_required(VERSION 4.0)

project(MyOS NONE)

# --------------------------------------------------
# Tools
# --------------------------------------------------

# Which processor the kernel is built for: a folder in kernel/arch.
# cmake/x86_64-elf-toolchain.cmake sets it for the 64-bit kernel.
if(NOT DEFINED MYOS_ARCH)
    set(MYOS_ARCH i386)
endif()
include(${CMAKE_SOURCE_DIR}/cmake/arch-${MYOS_ARCH}.cmake)

set(CMAKE_C_COMPILER ${MYOS_ARCH_TRIPLE}-gcc)
set(MYOS_OBJCOPY ${MYOS_ARCH_TRIPLE}-objcopy)
set(CMAKE_ASM_NASM_COMPILER nasm)
set(CMAKE_ASM_NASM_OBJECT_FORMAT ${MYOS_ARCH_NASM_FORMAT})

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

# Each kernel has programs of its own width. The x86_64 build also builds
# the 32-bit kernel and programs, and its os.bin holds both.
set(MYOS_PROGRAMS menu sh edit hello display)
if(NOT MYOS_ARCH STREQUAL "i386")
    include(${MYOS_ROOT}/cmake/i386_build.cmake)
endif()

include(${MYOS_ROOT}/cmake/boot.cmake)
include(${MYOS_ROOT}/cmake/apps.cmake)

include(${MYOS_ROOT}/cmake/user.cmake)

# --------------------------------------------------
# OS image
# --------------------------------------------------

set(OS_IMAGE ${MYOS_BUILD}/os.bin)

list(TRANSFORM MYOS_PROGRAMS APPEND .elf OUTPUT_VARIABLE OS_PROGRAMS)

set(SCRATCH_PROGRAMS ${OS_PROGRAMS} libtest.elf)
set(IMAGE_FILES ${KERNEL_BIN} ${OS_PROGRAMS})

if(NOT MYOS_ARCH STREQUAL "i386")
    # Built by another target: name the files, not the targets.
    list(APPEND IMAGE_FILES ${I386_KERNEL} ${I386_PROGRAMS})
    list(APPEND SCRATCH_PROGRAMS ${MYOS_BUILD}/hello32.elf ${MYOS_BUILD}/libtest32.elf)
endif()

add_custom_command(
    OUTPUT ${OS_IMAGE}

    COMMAND ${CMAKE_COMMAND}
            -DBUILD_DIR=${MYOS_BUILD}
            -DSOURCE_DIR=${MYOS_ROOT}
            -DOUTPUT=${OS_IMAGE}
            -DBOOT_DEFINES=${MYOS_BOOT_DEFINES}
            -P ${MYOS_ROOT}/cmake/build_image.cmake

    DEPENDS
        ${BOOT_BIN}
        ${STAGE2_BIN}
        ${IMAGE_FILES}
        ${MYOS_ROOT}/boot/image.asm
        ${MYOS_ROOT}/boot/boot_volume.inc
        ${MYOS_ROOT}/boot/layout.inc
        ${MYOS_ROOT}/boot/memory.inc
        ${MYOS_ROOT}/boot/uefi.asm
        ${MYOS_ROOT}/cmake/build_image.cmake

    COMMENT "Creating OS image..."
)

# Second drive for the disk tests.
set(SCRATCH_IMAGE ${MYOS_BUILD}/scratch.img)

add_custom_command(
    OUTPUT ${SCRATCH_IMAGE}

    COMMAND nasm
            ${MYOS_BOOT_DEFINES}
            -I${MYOS_BUILD}/
            -f bin
            ${MYOS_ROOT}/tools/scratch_disk.asm
            -o ${SCRATCH_IMAGE}

    DEPENDS
        ${MYOS_ROOT}/tools/scratch_disk.asm
        ${SCRATCH_PROGRAMS}

    COMMENT "Creating scratch disk..."
)

add_custom_target(scratch_disk DEPENDS ${SCRATCH_IMAGE})
add_dependencies(scratch_disk user_programs)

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

if(NOT MYOS_ARCH STREQUAL "i386")
    add_dependencies(os_image i386)
    add_dependencies(stage2 i386)
endif()
