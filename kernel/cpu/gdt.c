#include "gdt.h"

#include "string.h"

typedef struct
{
    uint16_t limit_low;
    uint16_t base_low;
    uint8_t  base_middle;
    uint8_t  access;
    uint8_t  granularity;   /* flags (high nibble) + limit 16..19 */
    uint8_t  base_high;
} __attribute__((packed)) gdt_entry_t;

typedef struct
{
    uint16_t limit;
    uint32_t base;
} __attribute__((packed)) gdt_pointer_t;

/* 32-bit Task State Segment (Intel SDM Vol. 3, 8.2.1). */
typedef struct
{
    uint32_t previous_task;
    uint32_t esp0;
    uint32_t ss0;
    uint32_t esp1;
    uint32_t ss1;
    uint32_t esp2;
    uint32_t ss2;
    uint32_t cr3;
    uint32_t eip;
    uint32_t eflags;
    uint32_t eax, ecx, edx, ebx;
    uint32_t esp, ebp, esi, edi;
    uint32_t es, cs, ss, ds, fs, gs;
    uint32_t ldt;
    uint16_t trap;
    uint16_t iomap_base;
} __attribute__((packed)) tss_t;

_Static_assert(sizeof(gdt_entry_t) == 8, "GDT entry must be 8 bytes");
_Static_assert(sizeof(tss_t) == 104, "TSS must be 104 bytes");

#define GDT_ENTRY_COUNT 6

/* Access byte */
#define GDT_PRESENT     0x80
#define GDT_RING3       0x60
#define GDT_SEGMENT     0x10   /* code/data (not system) */
#define GDT_EXECUTABLE  0x08
#define GDT_READ_WRITE  0x02
#define GDT_TSS_32_AVAILABLE 0x09

/* Flags: 4 KiB granularity, 32-bit */
#define GDT_FLAGS_4K_32 0xC0

static gdt_entry_t gdt[GDT_ENTRY_COUNT];
static gdt_pointer_t gdt_pointer;
static tss_t tss;

/* Defined in gdt_flush.asm */
extern void gdt_flush(const gdt_pointer_t* pointer);
extern void tss_flush(uint16_t selector);

static void gdt_set_entry(
    int index,
    uint32_t base,
    uint32_t limit,
    uint8_t access,
    uint8_t flags
)
{
    gdt[index].limit_low   = (uint16_t)(limit & 0xFFFF);
    gdt[index].base_low    = (uint16_t)(base & 0xFFFF);
    gdt[index].base_middle = (uint8_t)((base >> 16) & 0xFF);
    gdt[index].access      = access;
    gdt[index].granularity =
        (uint8_t)((flags & 0xF0) | ((limit >> 16) & 0x0F));
    gdt[index].base_high   = (uint8_t)((base >> 24) & 0xFF);
}

void gdt_initialize(uint32_t kernel_stack_top)
{
    gdt_set_entry(0, 0, 0, 0, 0);

    /* 0x08 kernel code, 0x10 kernel data: flat 4 GiB, ring 0 */
    gdt_set_entry(1, 0, 0xFFFFF,
        GDT_PRESENT | GDT_SEGMENT | GDT_EXECUTABLE | GDT_READ_WRITE,
        GDT_FLAGS_4K_32);

    gdt_set_entry(2, 0, 0xFFFFF,
        GDT_PRESENT | GDT_SEGMENT | GDT_READ_WRITE,
        GDT_FLAGS_4K_32);

    /* 0x18 user code, 0x20 user data: flat 4 GiB, ring 3 */
    gdt_set_entry(3, 0, 0xFFFFF,
        GDT_PRESENT | GDT_RING3 | GDT_SEGMENT |
        GDT_EXECUTABLE | GDT_READ_WRITE,
        GDT_FLAGS_4K_32);

    gdt_set_entry(4, 0, 0xFFFFF,
        GDT_PRESENT | GDT_RING3 | GDT_SEGMENT | GDT_READ_WRITE,
        GDT_FLAGS_4K_32);

    /* 0x28 TSS (byte granularity) */
    memset(&tss, 0, sizeof(tss));

    tss.ss0 = GDT_KERNEL_DATA_SELECTOR;
    tss.esp0 = kernel_stack_top;

    /* No I/O permission bitmap: base past the end of the TSS. */
    tss.iomap_base = sizeof(tss);

    gdt_set_entry(5, (uint32_t)&tss, sizeof(tss) - 1,
        GDT_PRESENT | GDT_TSS_32_AVAILABLE,
        0x00);

    gdt_pointer.limit = sizeof(gdt) - 1;
    gdt_pointer.base = (uint32_t)&gdt;

    gdt_flush(&gdt_pointer);
    tss_flush(GDT_TSS_SELECTOR);
}

void gdt_set_kernel_stack(uint32_t kernel_stack_top)
{
    tss.esp0 = kernel_stack_top;
}
