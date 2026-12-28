# --------------------------------------------------
# Build Stage 2 with the kernel sector count taken
# from the actual size of kernel.bin.
#
# Run with cmake -P. Required variables:
#   KERNEL, OUTPUT, SOURCE, INCLUDE_DIR, STAGE2_SECTORS
# --------------------------------------------------

foreach(VAR KERNEL OUTPUT SOURCE INCLUDE_DIR STAGE2_SECTORS)
    if(NOT DEFINED ${VAR})
        message(FATAL_ERROR "${VAR} is not defined")
    endif()
endforeach()

file(SIZE "${KERNEL}" KERNEL_SIZE)

math(EXPR KERNEL_SECTORS "(${KERNEL_SIZE} + 511) / 512")

message(STATUS "Kernel: ${KERNEL_SIZE} bytes (${KERNEL_SECTORS} sectors)")

execute_process(
    COMMAND nasm
        -D KERNEL_SECTORS=${KERNEL_SECTORS}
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
