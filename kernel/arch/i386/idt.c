#include "interrupts/idt.h"
#include "interrupts/apic.h"
#include "isr.h"
#include "syscall/syscall_numbers.h"

typedef struct
{
    uint16_t offset_low;
    uint16_t selector;
    uint8_t zero;
    uint8_t type_attributes;
    uint16_t offset_high;
} __attribute__((packed)) idt_entry_t;

typedef struct
{
    uint16_t limit;
    uint32_t base;
} __attribute__((packed)) idt_ptr_t;

static idt_entry_t idt[256];
static idt_ptr_t idt_pointer;

static void idt_set_gate(uint8_t vector, uint32_t handler, uint8_t type_attributes)
{
    idt[vector].offset_low = (uint16_t)(handler & 0xFFFF);

    idt[vector].selector = 0x08;
    idt[vector].zero = 0;
    idt[vector].type_attributes = type_attributes;

    idt[vector].offset_high = (uint16_t)((handler >> 16) & 0xFFFF);
}

/* 32-bit interrupt gates: interrupts are off inside the handler. */
#define IDT_KERNEL_GATE 0x8E /* int from ring 3 is a protection fault */
#define IDT_USER_GATE   0xEE /* programs may use int */

void idt_initialize(void)
{
    for (int i = 0; i < 256; ++i)
    {
        idt[i].offset_low = 0;
        idt[i].selector = 0;
        idt[i].zero = 0;
        idt[i].type_attributes = 0;
        idt[i].offset_high = 0;
    }

    idt_set_gate(0, (uint32_t)isr0, IDT_KERNEL_GATE);
    idt_set_gate(1, (uint32_t)isr1, IDT_KERNEL_GATE);
    idt_set_gate(2, (uint32_t)isr2, IDT_KERNEL_GATE);
    idt_set_gate(3, (uint32_t)isr3, IDT_KERNEL_GATE);
    idt_set_gate(4, (uint32_t)isr4, IDT_KERNEL_GATE);
    idt_set_gate(5, (uint32_t)isr5, IDT_KERNEL_GATE);
    idt_set_gate(6, (uint32_t)isr6, IDT_KERNEL_GATE);
    idt_set_gate(7, (uint32_t)isr7, IDT_KERNEL_GATE);
    idt_set_gate(8, (uint32_t)isr8, IDT_KERNEL_GATE);
    idt_set_gate(9, (uint32_t)isr9, IDT_KERNEL_GATE);
    idt_set_gate(10, (uint32_t)isr10, IDT_KERNEL_GATE);
    idt_set_gate(11, (uint32_t)isr11, IDT_KERNEL_GATE);
    idt_set_gate(12, (uint32_t)isr12, IDT_KERNEL_GATE);
    idt_set_gate(13, (uint32_t)isr13, IDT_KERNEL_GATE);
    idt_set_gate(14, (uint32_t)isr14, IDT_KERNEL_GATE);
    idt_set_gate(15, (uint32_t)isr15, IDT_KERNEL_GATE);
    idt_set_gate(16, (uint32_t)isr16, IDT_KERNEL_GATE);
    idt_set_gate(17, (uint32_t)isr17, IDT_KERNEL_GATE);
    idt_set_gate(18, (uint32_t)isr18, IDT_KERNEL_GATE);
    idt_set_gate(19, (uint32_t)isr19, IDT_KERNEL_GATE);
    idt_set_gate(20, (uint32_t)isr20, IDT_KERNEL_GATE);
    idt_set_gate(21, (uint32_t)isr21, IDT_KERNEL_GATE);
    idt_set_gate(22, (uint32_t)isr22, IDT_KERNEL_GATE);
    idt_set_gate(23, (uint32_t)isr23, IDT_KERNEL_GATE);
    idt_set_gate(24, (uint32_t)isr24, IDT_KERNEL_GATE);
    idt_set_gate(25, (uint32_t)isr25, IDT_KERNEL_GATE);
    idt_set_gate(26, (uint32_t)isr26, IDT_KERNEL_GATE);
    idt_set_gate(27, (uint32_t)isr27, IDT_KERNEL_GATE);
    idt_set_gate(28, (uint32_t)isr28, IDT_KERNEL_GATE);
    idt_set_gate(29, (uint32_t)isr29, IDT_KERNEL_GATE);
    idt_set_gate(30, (uint32_t)isr30, IDT_KERNEL_GATE);
    idt_set_gate(31, (uint32_t)isr31, IDT_KERNEL_GATE);

    idt_set_gate(32, (uint32_t)irq0, IDT_KERNEL_GATE);
    idt_set_gate(33, (uint32_t)irq1, IDT_KERNEL_GATE);
    idt_set_gate(34, (uint32_t)irq2, IDT_KERNEL_GATE);
    idt_set_gate(35, (uint32_t)irq3, IDT_KERNEL_GATE);
    idt_set_gate(36, (uint32_t)irq4, IDT_KERNEL_GATE);
    idt_set_gate(37, (uint32_t)irq5, IDT_KERNEL_GATE);
    idt_set_gate(38, (uint32_t)irq6, IDT_KERNEL_GATE);
    idt_set_gate(39, (uint32_t)irq7, IDT_KERNEL_GATE);
    idt_set_gate(40, (uint32_t)irq8, IDT_KERNEL_GATE);
    idt_set_gate(41, (uint32_t)irq9, IDT_KERNEL_GATE);
    idt_set_gate(42, (uint32_t)irq10, IDT_KERNEL_GATE);
    idt_set_gate(43, (uint32_t)irq11, IDT_KERNEL_GATE);
    idt_set_gate(44, (uint32_t)irq12, IDT_KERNEL_GATE);
    idt_set_gate(45, (uint32_t)irq13, IDT_KERNEL_GATE);
    idt_set_gate(46, (uint32_t)irq14, IDT_KERNEL_GATE);
    idt_set_gate(47, (uint32_t)irq15, IDT_KERNEL_GATE);

    idt_set_gate(APIC_SPURIOUS_VECTOR, (uint32_t)isr_spurious, IDT_KERNEL_GATE);

    idt_set_gate(SYSCALL_VECTOR, (uint32_t)isr_syscall, IDT_USER_GATE);

    idt_pointer.limit = sizeof(idt) - 1;

    idt_pointer.base = (uint32_t)&idt;
}

void idt_load(void)
{
    __asm__ volatile("lidt %0" : : "m"(idt_pointer));
}
