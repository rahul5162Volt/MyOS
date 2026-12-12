ENTRY(start)

/*
 * Physical memory layout limits (see boot/memory.inc).
 *
 * The kernel is loaded by stage 2 at 0x10000 in real mode, and its
 * .bss follows it. Everything must end below KERNEL_MEMORY_LIMIT so
 * it cannot run into the protected-mode stack (top 0x90000, reserved
 * from 0x8F000) or the EBDA / video memory above it.
 */
KERNEL_MEMORY_LIMIT = 0x80000;

SECTIONS
{
    . = 0x10000;

    .text :
    {
        KEEP(*(.text.entry))
        *(.text*)
    }

    .rodata :
    {
        *(.rodata*)
    }

    .data :
    {
        *(.data*)
    }

    .bss :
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

ASSERT(kernel_end <= KERNEL_MEMORY_LIMIT,
       "Kernel (including .bss) is too large: it would overlap the kernel stack at 0x8F000")
