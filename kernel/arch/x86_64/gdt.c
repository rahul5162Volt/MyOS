#include "gdt.h"

#include "arch.h"
#include "string.h"

/* 64-bit Task State Segment (Intel SDM Vol. 3, 8.7). */
typedef struct
{
    uint32_t reserved0;
    uint64_t rsp[3];
    uint64_t reserved1;
    uint64_t ist[7];
    uint64_t reserved2;
    uint16_t reserved3;
    uint16_t iomap_base;
} __attribute__((packed)) tss_t;

typedef struct
{
    uint16_t limit;
    uint64_t base;
} __attribute__((packed)) gdt_pointer_t;

_Static_assert(sizeof(tss_t) == 104, "TSS must be 104 bytes");

#define GDT_ENTRY_COUNT        8
#define DOUBLE_FAULT_STACK     4096
#define GDT_TSS_AVAILABLE_BITS 0x89ull /* present, 64-bit TSS */

/*
 * Flat descriptors: null, kernel code and data, 32-bit user code and
 * data, two entries for the TSS, then 64-bit user code.
 */
static uint64_t gdt[GDT_ENTRY_COUNT] = {
    0,
    0x00AF9A000000FFFFull,
    0x00CF92000000FFFFull,
    0x00CFFA000000FFFFull,
    0x00CFF2000000FFFFull,
    0,
    0,
    0x00AFFA000000FFFFull,
};

static tss_t tss;
static uint8_t double_fault_stack[DOUBLE_FAULT_STACK] __attribute__((aligned(16)));

/* Loads the table, reloads every segment register and the task register. */
static void gdt_load(const gdt_pointer_t* pointer)
{
    __asm__ volatile("lgdt %0\n\t"
                     "pushq %1\n\t"
                     "leaq 1f(%%rip), %%rax\n\t"
                     "pushq %%rax\n\t"
                     "lretq\n"
                     "1:\n\t"
                     "movl %2, %%eax\n\t"
                     "movl %%eax, %%ds\n\t"
                     "movl %%eax, %%es\n\t"
                     "movl %%eax, %%ss\n\t"
                     "movl %%eax, %%fs\n\t"
                     "movl %%eax, %%gs\n\t"
                     "movl %3, %%eax\n\t"
                     "ltr %%ax"
                     :
                     : "m"(*pointer), "i"(GDT_KERNEL_CODE_SELECTOR), "i"(GDT_KERNEL_DATA_SELECTOR),
                       "i"(GDT_TSS_SELECTOR)
                     : "rax", "memory");
}

void arch_initialize(uintptr_t kernel_stack_top)
{
    memset(&tss, 0, sizeof(tss));

    tss.rsp[0] = kernel_stack_top;
    tss.ist[GDT_IST_DOUBLE_FAULT - 1] = (uintptr_t)double_fault_stack + DOUBLE_FAULT_STACK;

    /* No I/O permission bitmap: base past the end of the TSS. */
    tss.iomap_base = sizeof(tss);

    uint64_t base = (uintptr_t)&tss;

    gdt[GDT_TSS_SELECTOR / 8] = (sizeof(tss) - 1) | ((base & 0xFFFFFFull) << 16) |
                                (GDT_TSS_AVAILABLE_BITS << 40) | (((base >> 24) & 0xFFull) << 56);
    gdt[GDT_TSS_SELECTOR / 8 + 1] = base >> 32;

    gdt_pointer_t pointer = {sizeof(gdt) - 1, (uintptr_t)gdt};

    gdt_load(&pointer);
}

void arch_set_kernel_stack(uintptr_t kernel_stack_top)
{
    tss.rsp[0] = kernel_stack_top;
}
