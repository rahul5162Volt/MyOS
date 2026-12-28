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

set(SIZES)

foreach(NAME menu sh edit hello display)
    file(SIZE "${BUILD_DIR}/${NAME}.elf" SIZE)
    string(TOUPPER ${NAME} UPPER)
    list(APPEND SIZES -D ${UPPER}_BYTES=${SIZE})
endforeach()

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
