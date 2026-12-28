#ifndef IO_H
#define IO_H

unsigned char inb(unsigned short port);
void outb(unsigned short port, unsigned char value);
unsigned int inl(unsigned short port);
void outl(unsigned short port, unsigned int value);

#endif
