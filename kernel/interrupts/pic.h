#ifndef PIC_H
#define PIC_H

void pic_initialize(void);
void pic_send_eoi(unsigned char irq);
void pic_unmask_irq(unsigned char irq);

/* Masks every input, for when the APIC takes over. */
void pic_disable(void);

/* Whether every input is masked. */
int pic_is_disabled(void);

#endif
