# --------------------------------------------------
# Build Stage 2 with each kernel's sector count taken
# from the actual size of its kernel.bin.
#
# Run with cmake -P. Required variables:
#   KERNEL32, OUTPUT, SOURCE, INCLUDE_DIR, STAGE2_SECTORS
# Optional: KERNEL64
# --------------------------------------------------

foreach(VAR KERNEL32 OUTPUT SOURCE INCLUDE_DIR STAGE2_SECTORS)
    if(NOT DEFINED ${VAR})
        message(FATAL_ERROR "${VAR} is not defined")
    endif()
endforeach()

set(COUNTS)

foreach(NAME KERNEL32 KERNEL64)
    if(DEFINED ${NAME})
        file(SIZE "${${NAME}}" SIZE)
        math(EXPR SECTORS "(${SIZE} + 511) / 512")
        message(STATUS "${NAME}: ${SIZE} bytes (${SECTORS} sectors)")
        list(APPEND COUNTS -D ${NAME}_SECTORS=${SECTORS})
    endif()
endforeach()

execute_process(
    COMMAND nasm
        ${COUNTS}
        -D STAGE2_SECTORS=${STAGE2_SECTORS}
        ${BOOT_DEFINES}
        -I${INCLUDE_DIR}/
        -f bin
        ${SOURCE}
        -o ${OUTPUT}
    RESULT_VARIABLE RESULT
)

if(RESULT)
    message(FATAL_ERROR "Failed to build Stage 2")
endif()
