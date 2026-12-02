#ifndef IDT_H
#define IDT_H

#include <stdint.h>

void idt_initialize(void);
void idt_load(void);

#endif
