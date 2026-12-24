/* The PC's hardware, for the files in this folder only. They supply hardware/hardware.h. */
#ifndef PC_H
#define PC_H

#include "../hardware/hardware.h"
#include "../panos/machine.h"

/* Writes a byte to an input/output port. */
static inline void outb(uint16_t port, uint8_t value)
{
    __asm__ volatile("outb %0, %1" : : "a"(value), "Nd"(port));
}

/* Reads a byte from an input/output port. */
static inline uint8_t inb(uint16_t port)
{
    uint8_t value;

    __asm__ volatile("inb %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}

/* What boot.S and the processor put on the stack for an interrupt. If this is changed, the program
   that was interrupted goes on with the changes. */
struct interrupt_frame {
    uint32_t edi, esi, ebp, esp, ebx, edx, ecx, eax;
    uint32_t number;
    uint32_t error;
    uint32_t eip, cs, eflags;
};

void interrupts_start(void);                   /* interrupts.c */
void exception(struct interrupt_frame *frame); /* exceptions.c */
void serial_start(void);                       /* serial.c */
void ports_start(void);                        /* ports.c */
void keyboard_start(void);                     /* keyboard.c */
void keyboard_interrupt(void);

#endif
