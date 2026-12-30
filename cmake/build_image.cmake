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

# The 64-bit build's image has both: its own kernel and programs as the
# 64-bit ones, the inner build's (i386/) as the 32-bit ones.
if(BOOT_DEFINES MATCHES "KERNEL64")
    set(DIR32 ${BUILD_DIR}/i386)
else()
    set(DIR32 ${BUILD_DIR})
endif()

set(SIZES ${BOOT_DEFINES})
set(KERNELS)

foreach(NAME menu sh edit hello display)
    string(TOUPPER ${NAME} UPPER)
    file(SIZE "${DIR32}/${NAME}.elf" SIZE)
    list(APPEND SIZES -D ${UPPER}_BYTES=${SIZE})
    if(BOOT_DEFINES MATCHES "KERNEL64")
        file(SIZE "${BUILD_DIR}/${NAME}.elf" SIZE)
        list(APPEND SIZES -D ${UPPER}64_BYTES=${SIZE})
    endif()
endforeach()

file(SIZE "${DIR32}/kernel.bin" SIZE)
math(EXPR SECTORS "(${SIZE} + 511) / 512")
list(APPEND KERNELS -D KERNEL32_SECTORS=${SECTORS})
if(BOOT_DEFINES MATCHES "KERNEL64")
    file(SIZE "${BUILD_DIR}/kernel.bin" SIZE)
    math(EXPR SECTORS "(${SIZE} + 511) / 512")
    list(APPEND KERNELS -D KERNEL64_SECTORS=${SECTORS})
endif()

# The UEFI loader is a file on the volume, so it is built first.
execute_process(
    COMMAND nasm
        ${BOOT_DEFINES}
        ${KERNELS}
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
        ${KERNELS}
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
