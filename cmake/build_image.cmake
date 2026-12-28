# --------------------------------------------------
# Build os.bin. NASM lays out the FAT volume with the
# programs, so it needs their sizes.
#
# Run with cmake -P. Required variables:
#   BUILD_DIR, SOURCE_DIR, OUTPUT
# --------------------------------------------------

foreach(VAR BUILD_DIR SOURCE_DIR OUTPUT)
    if(NOT DEFINED ${VAR})
        message(FATAL_ERROR "${VAR} is not defined")
    endif()
endforeach()

set(SIZES ${BOOT_DEFINES})

# The 64-bit image has no programs yet.
set(PROGRAMS menu sh edit hello display)
if("-DKERNEL64" IN_LIST BOOT_DEFINES)
    set(PROGRAMS)
endif()

foreach(NAME ${PROGRAMS})
    file(SIZE "${BUILD_DIR}/${NAME}.elf" SIZE)
    string(TOUPPER ${NAME} UPPER)
    list(APPEND SIZES -D ${UPPER}_BYTES=${SIZE})
endforeach()

file(SIZE "${BUILD_DIR}/kernel.bin" SIZE)
list(APPEND SIZES -D KERNEL_BYTES=${SIZE})

# The UEFI loader is a file on the volume, so it is built first.
execute_process(
    COMMAND nasm
        ${BOOT_DEFINES}
        -I${SOURCE_DIR}/boot/
        -f bin
        ${SOURCE_DIR}/boot/uefi.asm
        -o ${BUILD_DIR}/BOOTX64.EFI
    RESULT_VARIABLE RESULT
)

if(RESULT)
    message(FATAL_ERROR "Failed to build the UEFI loader")
endif()

file(SIZE "${BUILD_DIR}/BOOTX64.EFI" SIZE)
list(APPEND SIZES -D LOADER_BYTES=${SIZE})

execute_process(
    COMMAND nasm
        ${SIZES}
        -I${BUILD_DIR}/
        -I${SOURCE_DIR}/boot/
        -f bin
        ${SOURCE_DIR}/boot/image.asm
        -o ${OUTPUT}
    RESULT_VARIABLE RESULT
)

if(RESULT)
    message(FATAL_ERROR "Failed to build the OS image")
endif()
