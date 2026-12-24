/* The processor's exceptions. If a command of the kernel was running, it is told. If not, it is a
   fault in the kernel, and that stops. */
#include "pc.h"

/* The processor's exceptions, as the 32016 numbers its traps. */
static uint32_t trap_of(uint32_t number)
{
    enum {
        ADDRESS = 2,
        FLOATING_POINT = 3,
        ILLEGAL_INSTRUCTION = 4,
        DIVIDE_BY_ZERO = 6,
        FLAG = 7,
        BREAKPOINT = 8,
        TRACE = 9,
    };

    static const uint8_t errors[] = {
        [0] = DIVIDE_BY_ZERO,
        [1] = TRACE,
        [3] = BREAKPOINT,
        [4] = FLAG,
        [5] = FLAG,
        [6] = ILLEGAL_INSTRUCTION,
        [7] = ILLEGAL_INSTRUCTION,
        [10] = ADDRESS,
        [11] = ADDRESS,
        [12] = ADDRESS,
        [13] = ADDRESS,
        [14] = ADDRESS,
        [16] = FLOATING_POINT,
        [17] = ADDRESS,
        [19] = FLOATING_POINT,
    };
    uint32_t error = number < sizeof errors ? errors[number] : 0;

    return error != 0 ? error : ILLEGAL_INSTRUCTION;
}

/* Puts the flags where the 32016 has the ones that mean the same: C, Z, N and F. */
static uint32_t psr_of_flags(uint32_t flags)
{
    return (flags & 1) | (flags & 0xC0) | (flags >> 6 & 0x20);
}

/* Reports an exception in the kernel itself, and stops. */
static void stop_for_exception(const struct interrupt_frame *frame)
{
    static const char start[] = "*NException ";
    static const char at[] = " at ";
    static const char error[] = ", error ";

    Debug_WriteS(start, sizeof start);
    Debug_WriteHex(frame->number, 2);
    Debug_WriteS(at, sizeof at);
    Debug_WriteHex(frame->eip, 8);
    Debug_WriteS(error, sizeof error);
    Debug_WriteHex(frame->error, 8);
    Machine_Stop();
}

void exception(struct interrupt_frame *frame)
{
    struct environment place = {
        .pc = frame->eip,
        .sp = (address_t)(uintptr_t)(&frame->eflags + 1),
        .fp = frame->ebp,
        .psr = psr_of_flags(frame->eflags),
        .r = {frame->eax, frame->ecx, frame->edx, frame->ebx, frame->esi, frame->edi, frame->error},
    };

    if (!system_exception(trap_of(frame->number), &place)) {
        stop_for_exception(frame);
    }
    frame->eip = place.pc;
    frame->eax = place.r[0];
    frame->ecx = place.r[1];
    frame->edx = place.r[2];
    frame->ebx = place.r[3];
    frame->esi = place.r[4];
    frame->edi = place.r[5];
}

/* ---- The stack ---- */

/* The start of a C procedure's part of the stack. */
struct stack_frame {
    const struct stack_frame *caller;
    uint32_t return_address;
};

bool hardware_find_caller(struct environment *place, const void *frame, uint32_t count)
{
    const struct stack_frame *found = frame;

    for (uint32_t i = 0; i < count; i++) {
        found = found->caller;
    }
    place->pc = found->return_address;
    place->sp = (address_t)(uintptr_t)(found + 1);
    place->fp = (address_t)(uintptr_t)found->caller;
    return true;
}
