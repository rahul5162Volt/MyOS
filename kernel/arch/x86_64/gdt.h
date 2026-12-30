#ifndef GDT_H
#define GDT_H

/* The 64-bit TSS descriptor takes two entries. */
#define GDT_KERNEL_CODE_SELECTOR  0x08
#define GDT_KERNEL_DATA_SELECTOR  0x10
#define GDT_USER_CODE_SELECTOR    0x1B /* 32-bit programs */
#define GDT_USER_DATA_SELECTOR    0x23
#define GDT_TSS_SELECTOR          0x28
#define GDT_USER_CODE_64_SELECTOR 0x3B /* 64-bit programs */

/* The double fault handler's own stack: entry 1 of the TSS's table. */
#define GDT_IST_DOUBLE_FAULT 1

#endif
