#include "pic.h"
#include "io.h"

#define PIC1_COMMAND 0x20
#define PIC1_DATA    0x21

#define PIC2_COMMAND 0xA0
#define PIC2_DATA    0xA1

#define PIC_EOI 0x20

void pic_initialize(void)
{
    unsigned char mask1 = inb(PIC1_DATA);
    unsigned char mask2 = inb(PIC2_DATA);

    outb(PIC1_COMMAND, 0x11);
    outb(PIC2_COMMAND, 0x11);

    outb(PIC1_DATA, 0x20);
    outb(PIC2_DATA, 0x28);

    outb(PIC1_DATA, 0x04);
    outb(PIC2_DATA, 0x02);

    outb(PIC1_DATA, 0x01);
    outb(PIC2_DATA, 0x01);

    outb(PIC1_DATA, mask1);
    outb(PIC2_DATA, mask2);
}

void pic_send_eoi(unsigned char irq)
{
    if (irq >= 8)
    {
        outb(PIC2_COMMAND, PIC_EOI);
    }

    outb(PIC1_COMMAND, PIC_EOI);
}

void pic_unmask_irq(unsigned char irq)
{
    if (irq < 8)
    {
        unsigned char mask = inb(PIC1_DATA);
        mask &= (unsigned char)~(1u << irq);
        outb(PIC1_DATA, mask);
    }
    else if (irq < 16)
    {
        unsigned char mask = inb(PIC2_DATA);
        mask &= (unsigned char)~(1u << (irq - 8));
        outb(PIC2_DATA, mask);

        mask = inb(PIC1_DATA);
        mask &= (unsigned char)~(1u << 2);
        outb(PIC1_DATA, mask);
    }
}

void pic_disable(void)
{
    outb(PIC1_DATA, 0xFF);
    outb(PIC2_DATA, 0xFF);
}

int pic_is_disabled(void)
{
    return inb(PIC1_DATA) == 0xFF && inb(PIC2_DATA) == 0xFF;
}
