ENTRY(start)

/*
 * The 64-bit kernel, linked in the top 2 GiB.
 *
 * Stage 2 loads the kernel image at physical 0x10000 (its load address,
 * LMA). The kernel is linked to run at KERNEL_VIRTUAL_BASE + 0x10000
 * (its virtual address, VMA); kernel_entry.asm turns on paging with
 * that mapping before it calls any C code.
 *
 * Everything, including .bss, must end below physical
 * KERNEL_MEMORY_LIMIT so it cannot run into the kernel stack (top
 * 0x90000, reserved from 0x8F000) or the EBDA / video memory above it.
 *
 * Keep KERNEL_VIRTUAL_BASE in sync with vm_layout.h and
 * kernel_entry.asm in this folder.
 */
KERNEL_VIRTUAL_BASE = 0xFFFFFFFF80000000;
KERNEL_LOAD_ADDRESS = 0x10000;
KERNEL_MEMORY_LIMIT = 0x80000;

SECTIONS
{
    . = KERNEL_VIRTUAL_BASE + KERNEL_LOAD_ADDRESS;

    .text : AT(ADDR(.text) - KERNEL_VIRTUAL_BASE)
    {
        KEEP(*(.text.entry))
        *(.text*)
    }

    .rodata : AT(ADDR(.rodata) - KERNEL_VIRTUAL_BASE)
    {
        *(.rodata*)
    }

    .data : AT(ADDR(.data) - KERNEL_VIRTUAL_BASE)
    {
        *(.data*)
    }

    .bss : AT(ADDR(.bss) - KERNEL_VIRTUAL_BASE)
    {
        bss_start = .;
        *(.bss*)
        *(COMMON)
    }

    kernel_end = .;

    /DISCARD/ :
    {
        *(.eh_frame*)
        *(.comment)
        *(.note*)
    }
}

ASSERT(kernel_end - KERNEL_VIRTUAL_BASE <= KERNEL_MEMORY_LIMIT,
       "Kernel (including .bss) is too large: it would overlap the kernel stack at 0x8F000")
