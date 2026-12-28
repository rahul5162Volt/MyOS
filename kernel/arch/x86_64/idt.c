#include "interrupts/idt.h"
#include "interrupts/apic.h"
#include "gdt.h"

#include <stdint.h>

typedef struct
{
    uint16_t offset_low;
    uint16_t selector;
    uint8_t ist;
    uint8_t type_attributes;
    uint16_t offset_middle;
    uint32_t offset_high;
    uint32_t reserved;
} __attribute__((packed)) idt_entry_t;

typedef struct
{
    uint16_t limit;
    uint64_t base;
} __attribute__((packed)) idt_ptr_t;

_Static_assert(sizeof(idt_entry_t) == 16, "IDT entry must be 16 bytes");

/* isr.asm: exceptions 0-31, then IRQs 0-15. */
#define IDT_STUB_COUNT 48

extern const uintptr_t isr_stubs[IDT_STUB_COUNT];
extern void isr_spurious(void);

static idt_entry_t idt[256];
static idt_ptr_t idt_pointer;

/* An interrupt gate: interrupts are off inside the handler. */
static void idt_set_gate(unsigned vector, uintptr_t handler, uint8_t ist)
{
    idt[vector].offset_low = (uint16_t)handler;
    idt[vector].selector = GDT_KERNEL_CODE_SELECTOR;
    idt[vector].ist = ist;
    idt[vector].type_attributes = 0x8E;
    idt[vector].offset_middle = (uint16_t)(handler >> 16);
    idt[vector].offset_high = (uint32_t)(handler >> 32);
}

void idt_initialize(void)
{
    for (unsigned vector = 0; vector < IDT_STUB_COUNT; ++vector)
    {
        /* A double fault may come from a bad stack: give it another. */
        idt_set_gate(vector, isr_stubs[vector], vector == 8 ? GDT_IST_DOUBLE_FAULT : 0);
    }

    idt_set_gate(APIC_SPURIOUS_VECTOR, (uintptr_t)isr_spurious, 0);

    /* The int 0x80 gate comes with programs (#100). */

    idt_pointer.limit = sizeof(idt) - 1;
    idt_pointer.base = (uintptr_t)idt;
}

void idt_load(void)
{
    __asm__ volatile("lidt %0" : : "m"(idt_pointer));
}
