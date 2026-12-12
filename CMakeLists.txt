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
    ${MYOS_ROOT}/drivers
    ${MYOS_ROOT}/drivers/vga
    ${MYOS_ROOT}/drivers/keyboard
    ${MYOS_ROOT}/drivers/serial

    ${MYOS_ROOT}/kernel
    ${MYOS_ROOT}/kernel/memory
    ${MYOS_ROOT}/kernel/memory/heap
    ${MYOS_ROOT}/kernel/lib
    ${MYOS_ROOT}/kernel/log

    ${MYOS_ROOT}/hardware/io
    ${MYOS_ROOT}/hardware/video

    ${MYOS_ROOT}/graphics

    ${MYOS_ROOT}/filesystem
    ${MYOS_ROOT}/filesystem/core

    ${MYOS_ROOT}/editor
    ${MYOS_ROOT}/editor/core
    ${MYOS_ROOT}/editor/document
    ${MYOS_ROOT}/editor/clipboard
    ${MYOS_ROOT}/editor/cursor
    ${MYOS_ROOT}/editor/edit
    ${MYOS_ROOT}/editor/input
    ${MYOS_ROOT}/editor/lines
    ${MYOS_ROOT}/editor/navigation
    ${MYOS_ROOT}/editor/render
    ${MYOS_ROOT}/editor/selection
    ${MYOS_ROOT}/editor/text
    ${MYOS_ROOT}/editor/undo

    ${MYOS_ROOT}/ui
    ${MYOS_ROOT}/ui/core
    ${MYOS_ROOT}/ui/screen
    ${MYOS_ROOT}/ui/window
    ${MYOS_ROOT}/ui/layout
    ${MYOS_ROOT}/ui/text
    ${MYOS_ROOT}/ui/render
    ${MYOS_ROOT}/ui/font

    ${MYOS_ROOT}/tests/integration/ui

    ${MYOS_ROOT}/os
    ${MYOS_ROOT}/os/startup
    ${MYOS_ROOT}/os/main
    ${MYOS_ROOT}/os/applications
    
    ${MYOS_ROOT}/apps
)

# --------------------------------------------------
# Build modules
# --------------------------------------------------

include(${MYOS_ROOT}/cmake/drivers.cmake)
include(${MYOS_ROOT}/cmake/filesystem.cmake)
include(${MYOS_ROOT}/cmake/editor.cmake)
include(${MYOS_ROOT}/cmake/ui.cmake)
include(${MYOS_ROOT}/cmake/ui_tests.cmake)
include(${MYOS_ROOT}/cmake/os.cmake)
include(${MYOS_ROOT}/cmake/kernel.cmake)
include(${MYOS_ROOT}/cmake/boot.cmake)
include(${MYOS_ROOT}/cmake/apps.cmake)

# --------------------------------------------------
# OS image
# --------------------------------------------------

set(OS_IMAGE ${MYOS_BUILD}/os.bin)

add_custom_command(
    OUTPUT ${OS_IMAGE}

    COMMAND nasm
            -I${MYOS_BUILD}/
            -f bin
            ${MYOS_ROOT}/boot/image.asm
            -o ${OS_IMAGE}

    DEPENDS
        ${BOOT_BIN}
        ${STAGE2_BIN}
        ${KERNEL_BIN}
        ${MYOS_ROOT}/boot/image.asm

    COMMENT "Creating OS image..."
)

add_custom_target(
    os_image
    ALL
    DEPENDS ${OS_IMAGE}
)

add_dependencies(
    os_image
    bootloader
    stage2
    kernel_bin
)