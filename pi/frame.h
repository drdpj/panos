/* What the processor of a Pi leaves when something interrupts it. */
#ifndef FRAME_H
#define FRAME_H

#include <stdint.h>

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

#endif
