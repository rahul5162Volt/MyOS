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

    COMMENT "Building bootloader..."
)

add_custom_target(
    bootloader
    DEPENDS ${BOOT_BIN}
)

# --------------------------------------------------
# Stage 2
# --------------------------------------------------

set(STAGE2_BIN ${MYOS_BUILD}/stage2.bin)

math(EXPR STAGE2_BYTES "${STAGE2_SECTORS} * 512")

add_custom_command(
    OUTPUT ${STAGE2_BIN}

    COMMAND nasm
            -D KERNEL_SECTORS=${KERNEL_SECTORS}
            -D STAGE2_SECTORS=${STAGE2_SECTORS}
            -I${MYOS_ROOT}/boot/
            -f bin
            ${MYOS_ROOT}/boot/stage2.asm
            -o ${STAGE2_BIN}

    COMMAND powershell
            -NoProfile
            -Command
            "if ((Get-Item '${STAGE2_BIN}').Length -gt ${STAGE2_BYTES}) { Write-Error 'Stage2 is too large'; exit 1 }; fsutil file seteof '${STAGE2_BIN}' ${STAGE2_BYTES}"

    DEPENDS
        ${MYOS_ROOT}/boot/stage2.asm
        ${MYOS_ROOT}/boot/disk.asm
        ${MYOS_ROOT}/boot/vbe.asm
        ${MYOS_ROOT}/boot/memory_map.asm
        ${MYOS_ROOT}/boot/memory.inc
        ${MYOS_ROOT}/boot/vbe.inc

    COMMENT "Building Stage 2..."
)

add_custom_target(
    stage2
    DEPENDS ${STAGE2_BIN}
)