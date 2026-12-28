# --------------------------------------------------
# Drivers
# --------------------------------------------------

set(DRIVER_SOURCES
    ${MYOS_ROOT}/drivers/acpi/acpi.c
    ${MYOS_ROOT}/drivers/disk/ahci.c
    ${MYOS_ROOT}/drivers/disk/ata.c
    ${MYOS_ROOT}/drivers/disk/block.c
    ${MYOS_ROOT}/drivers/disk/block_cache.c
    ${MYOS_ROOT}/drivers/disk/boot_disk.c
    ${MYOS_ROOT}/drivers/input/input.c
    ${MYOS_ROOT}/drivers/input/keyboard.c
    ${MYOS_ROOT}/drivers/input/mouse.c
    ${MYOS_ROOT}/drivers/input/ps2.c
    ${MYOS_ROOT}/drivers/pci/pci.c
    ${MYOS_ROOT}/drivers/rtc/rtc.c
    ${MYOS_ROOT}/drivers/serial/serial.c
    ${MYOS_ROOT}/drivers/usb/usb.c
    ${MYOS_ROOT}/drivers/usb/usb_hid.c
    ${MYOS_ROOT}/drivers/usb/xhci.c
    ${MYOS_ROOT}/drivers/video/framebuffer.c
)