/* What the processor finds wrong, and interrupts. If a command of the kernel was running, it is
   told. If not, it is a fault in the kernel, and that stops. */
#include "pi.h"

/* The 32016's traps. */
enum {
    TRAP_ADDRESS = 2,
    TRAP_CALL = 5,
    TRAP_ILLEGAL_INSTRUCTION = 4,
    TRAP_DIVIDE = 6,
};

enum {
    KEPT_REGISTERS = 8, /* that struct environment has room for */
};

#ifdef __aarch64__
enum {
    FRAME_POINTER = 29,
};
#else
enum {
    FRAME_POINTER = 11,
};
#endif

/* These processors don't mind a division by 0. So the code that divides looks for that, and has an
   instruction that will never be one, with a number that says so. */
#ifdef __aarch64__
static const uint32_t DIVISION_BY_ZERO = 0x00000006;
#else
static const uint32_t DIVISION_BY_ZERO = 0xE7F000F6;
#endif

static uint32_t trap_of(enum exception kind, uintptr_t place)
{
    switch (kind) {
    case EXCEPTION_CALL:
        return TRAP_CALL;
    case EXCEPTION_CODE:
    case EXCEPTION_DATA:
        return TRAP_ADDRESS;
    default:
        return *(const uint32_t *)place == DIVISION_BY_ZERO ? TRAP_DIVIDE
                                                            : TRAP_ILLEGAL_INSTRUCTION;
    }
}

/* Puts the flags where the 32016 has the ones that mean the same: C, Z, N and F. */
static uint32_t psr_of_flags(uint32_t flags)
{
    return (flags >> 29 & 1) | (flags >> 24 & 0xC0) | (flags >> 23 & 0x20);
}

/* Reports an exception in the kernel itself, and stops. */
_Noreturn static void stop_for_exception(const struct interrupt_frame *frame, enum exception kind)
{
    static const char start[] = "*NException ";
    static const char at[] = " at ";

    Debug_WriteS(start, sizeof start);
    Debug_WriteHex(kind, 2);
    Debug_WriteS(at, sizeof at);
    Debug_WriteHex((uint32_t)frame->pc, 8);
    Machine_Stop();
    hardware_stop();
}

/* While this is true, an address that isn't there is only noted. */
static volatile bool is_trying;
static volatile bool has_failed;

bool exception_try(uint32_t offset)
{
    has_failed = false;
    is_trying = true;
    (void)pi_read(offset);
    is_trying = false;
    return !has_failed;
}

/* The boot files call this for every exception and interrupt. */
void exception(struct interrupt_frame *frame, enum exception kind)
{
    struct environment place = {
        .pc = ADDRESS_OF(frame->pc),
        .sp = ADDRESS_OF(frame + 1),
        .fp = ADDRESS_OF(frame->r[FRAME_POINTER]),
        .psr = psr_of_flags((uint32_t)frame->flags),
    };

    if (kind == EXCEPTION_INTERRUPT) {
        timer_interrupt();
        frame->pc = system_after_interrupt(frame->pc);
        return;
    }
    if (kind == EXCEPTION_DATA && is_trying) {
        has_failed = true;
        frame->pc += 4; /* go on after the instruction */
        return;
    }
    for (uint32_t i = 0; i < KEPT_REGISTERS; i++) {
        place.r[i] = (uint32_t)frame->r[i];
    }
    if (!system_exception(trap_of(kind, frame->pc), &place)) {
        stop_for_exception(frame, kind);
    }
    frame->pc = (uintptr_t)AT(place.pc);
    for (uint32_t i = 0; i < KEPT_REGISTERS; i++) {
        if (place.r[i] != (uint32_t)frame->r[i]) { /* a register may have 64 bits */
            frame->r[i] = place.r[i];
        }
    }
}

/* ---- The stack ---- */

/* The start of a C procedure's part of the stack. */
struct stack_frame {
    const struct stack_frame *caller;
    uintptr_t return_address;
};

bool hardware_find_caller(struct environment *place, const void *frame, uint32_t count)
{
    const struct stack_frame *found = frame;

    for (uint32_t i = 0; i < count; i++) {
        found = found->caller;
    }
    place->pc = ADDRESS_OF(found->return_address);
    place->sp = ADDRESS_OF(found + 1);
    place->fp = ADDRESS_OF(found->caller);
    return true;
}
