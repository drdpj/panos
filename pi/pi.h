/* The Raspberry Pi's hardware, for the files in this folder only. They supply hardware/hardware.h.
   This is for the Pi 1, Zero, 2 and 3, as either 32-bit or AArch64 code. */
#ifndef PI_H
#define PI_H

#include "../hardware/hardware.h"
#include "../panos/machine.h"

/* ---- Memory ---- */

/* Where things are. The kernel is at the beginning, and may have 64 MB. */
enum {
    PANOS_MEMORY = 0x4000000,  /* the 16 MB from Machine_Base */
    SHARED_MEMORY = 0x5000000, /* what the processor and other chips both use. It isn't cached */
    SHARED_SIZE = 0x200000,
    SHARED_MAILBOX = SHARED_MEMORY, /* a part of it for each file that needs one */
    SHARED_USB = SHARED_MEMORY + 0x1000,
    MEMORY_BLOCK = 0x200000, /* the caches are set for as much as this at a time */
};

/* The other chips see all memory from here, past the graphics chip's cache. */
static const uint32_t BUS_MEMORY = 0xC0000000u;

/* The registers of the Pi's chip begin here. It is one of two places. */
extern uintptr_t pi_registers;

/* How far each part's registers are from there. */
enum {
    TIMER = 0x003000,
    INTERRUPTS = 0x00B200,
    MAILBOX = 0x00B880,
    CLOCKS = 0x101000,
    PINS = 0x200000,
    SERIAL = 0x201000,
    SOUND = 0x20C000,
    SMALL_SERIAL = 0x215000,
    CARD = 0x300000,
    USB = 0x980000,
};

/* Makes sure that what was written before this is written before what comes after. */
static inline void pi_barrier(void)
{
#ifdef __aarch64__
    __asm__ volatile("dsb sy" : : : "memory");
#else
    __asm__ volatile("mcr p15, 0, %0, c7, c10, 4" : : "r"(0) : "memory");
#endif
}

static inline uint32_t pi_read(uint32_t offset)
{
    const uint32_t value = *(volatile uint32_t *)(pi_registers + offset);

    pi_barrier();
    return value;
}

static inline void pi_write(uint32_t offset, uint32_t value)
{
    pi_barrier();
    *(volatile uint32_t *)(pi_registers + offset) = value;
}

/* ---- The processor ---- */

#ifdef __aarch64__
enum {
    REGISTER_COUNT = 31,
};
#else
enum {
    REGISTER_COUNT = 14, /* the 14th is LR. SP comes from where the frame is */
};
#endif

/* What boot32.S or boot64.S puts on the stack for an interrupt. If this is changed, the program
   that was interrupted goes on with the changes. */
struct interrupt_frame {
    uintptr_t r[REGISTER_COUNT];
    uintptr_t pc;
    uintptr_t flags;
#ifdef __aarch64__
    uintptr_t unused; /* the stack must be a multiple of 16 */
#endif
};

/* Why the processor stopped. The boot files give these numbers. */
enum exception {
    EXCEPTION_ILLEGAL = 1,
    EXCEPTION_CALL = 2,
    EXCEPTION_CODE = 3, /* it couldn't get an instruction */
    EXCEPTION_DATA = 4,
    EXCEPTION_INTERRUPT = 5,
    EXCEPTION_OTHER = 6,
};

/* memory32.c or memory64.c */
void memory_start(uint32_t registers);
/* Stops the caching of some memory, which is made a number of whole blocks. */
void memory_share(uintptr_t address, uint32_t size);

/* exceptions.c */
void exception(struct interrupt_frame *frame, enum exception kind);
/* Is there a register here? An emulator may leave out a part of the chip. */
bool exception_try(uint32_t offset);

/* timer.c */
void timer_start(void);
void timer_interrupt(void);
uint32_t timer_now(void); /* in microseconds */
void timer_delay(uint32_t microseconds);
/* Waits until these bits of a register are all 1 or all 0, but not longer than some time. */
bool timer_wait(uint32_t offset, uint32_t bits, bool are_set, uint32_t microseconds);

/* mailbox.c. A message is a number that says what is wanted, and some words that are replaced with
   the answer. */
bool mailbox_ask(uint32_t what, uint32_t *words, uint32_t count);
/* Whether something is being asked now. Then an interrupt must not ask for anything. */
bool mailbox_is_busy(void);
void mailbox_get_options(char *to, uint32_t size);
void mailbox_power(uint32_t device);
uint32_t mailbox_clock(uint32_t clock); /* in cycles a second */

void picture_tick(void); /* picture.c */

/* serial.c */
void serial_start(void);
void serial_tick(void);

/* pins.c */
enum {
    PIN_IN = 0,
    PIN_OUT = 1,
    PIN_0 = 4, /* one of the other jobs that a pin can have */
    PIN_3 = 7,
};

void pins_set(uint32_t first, uint32_t last, uint32_t job);

/* usb.c, usb_device.c and usb_transfer.c have usb.h */
void keyboard_start(void); /* keyboard.c */
void keyboard_tick(void);

#endif
