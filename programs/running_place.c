/* Where a program is, for Handler: places, and the procedures that deal with errors and events. */
#include "running.h"
#include "running_private.h"

/* Which parts of a place are known, as the bits of its first word. */
enum {
    KNOWN_PC = 1u << 0,
    KNOWN_SP = 1u << 1,
    KNOWN_FP = 1u << 2,
    KNOWN_PSR = 1u << 3,
    KNOWN_MODULE = 1u << 4,
    KNOWN_R = 1u << 5, /* and the 7 after it */
    KNOWN_F = 1u << 13,
    KNOWN_FSR = 1u << 21,
    KNOWN_EVERYTHING = 0x3FFFFF,
    KNOWN_OF_CALLER = KNOWN_PC | KNOWN_SP | KNOWN_FP | KNOWN_MODULE,
};

enum {
    MODULE_LIMIT = 0x10000, /* the entries of modules are below this */
    CALLER_WORDS = 2,       /* the caller's module and address, which a call puts on the stack */
};

/* ---- Modules ---- */

static bool is_word_address(address_t address)
{
    return address != 0 && address <= CPU_ADDRESS_BITS && address % 4 == 0;
}

const struct module *running_module(uint32_t number)
{
    const struct module *module = AT(number);

    if (number >= MODULE_LIMIT || !is_word_address(number)) {
        return 0;
    }
    return is_word_address(module->links) && module->code != 0 ? module : 0;
}

/* ---- Places ---- */

void running_get_place(struct environment *place)
{
    const struct cpu *cpu = &running_cpu;

    place->valid = KNOWN_EVERYTHING;
    place->pc = cpu->pc;
    place->sp = cpu->sp;
    place->fp = cpu->fp;
    place->psr = cpu->psr;
    place->module = cpu->module;
    place->fsr = cpu->fsr;
    for (uint32_t i = 0; i < 8; i++) {
        place->r[i] = cpu->r[i];
        place->f[i] = cpu->f[i];
    }
}

/* Finds the place that called a procedure of Panos. The return address and then the module are on
   the stack, and then the arguments. */
static void get_calling_place(struct environment *place, uint32_t arguments)
{
    const struct cpu *cpu = &running_cpu;

    running_get_place(place);
    place->pc = cpu_load(cpu, cpu->sp);
    place->module = cpu_load(cpu, cpu->sp + 4) & 0xFFFF;
    place->sp = cpu->sp + (4 * (CALLER_WORDS + arguments));
}

/* Acorn: 0BB54 */
void running_get_caller(struct environment *place, uint32_t arguments)
{
    get_calling_place(place, arguments);
    place->valid = KNOWN_OF_CALLER;
}

/* Acorn: 0BAF8 */
void running_resume(const struct environment *place)
{
    struct cpu *cpu = &running_cpu;
    const uint32_t valid = place->valid;

    running_resumed = true;
    cpu->pc = (valid & KNOWN_PC) != 0 ? place->pc : cpu->pc;
    cpu->sp = (valid & KNOWN_SP) != 0 ? place->sp : cpu->sp;
    cpu->fp = (valid & KNOWN_FP) != 0 ? place->fp : cpu->fp;
    cpu->fsr = (valid & KNOWN_FSR) != 0 ? place->fsr : cpu->fsr;
    if ((valid & KNOWN_PSR) != 0) {
        cpu->psr = (place->psr & 0xFF) | CPU_USER | CPU_USER_STACK;
    }
    if ((valid & KNOWN_MODULE) != 0) {
        cpu->module = place->module;
        cpu->sb = cpu_load(cpu, place->module);
    }
    for (uint32_t i = 0; i < 8; i++) {
        cpu->r[i] = (valid & ((uint32_t)KNOWN_R << i)) != 0 ? place->r[i] : cpu->r[i];
        cpu->f[i] = (valid & ((uint32_t)KNOWN_F << i)) != 0 ? place->f[i] : cpu->f[i];
    }
}

/* ---- Errors ---- */

/* One of the processor's traps. The errors for these have the same numbers. */
void running_exception(enum cpu_trap trap)
{
    struct environment place;

    running_get_place(&place);
    Handler_Signalled(PANOS_ERROR(0, trap), &place);
}

/* The two words are what the program gave. If the highest four bits of an error are 14, it is one
   of the processor's that a program passes on, and the second word is what was in R1. */
void running_signal(result_t error, uint32_t second)
{
    enum {
        ARGUMENTS = 2,
        PASSED_ON = 14,
    };
    struct environment place;

    get_calling_place(&place, ARGUMENTS);
    if ((uint32_t)error >> 28 == PASSED_ON) {
        place.r[1] = second;
    }
    Handler_Signalled(error, &place);
}

/* ---- Handlers ---- */

/* What a module is told when its program starts or stops. */
struct notice {
    address_t handler;
    uint32_t request;
    uint32_t reason;
};

static result_t give_notice(const void *argument)
{
    const struct notice *notice = argument;
    const uint32_t arguments[] = {notice->request, notice->reason, 0, 0};

    return (result_t)running_call(notice->handler, arguments, 4, LEVEL_PROGRAM);
}

/* A module can do a lot when its program starts. Those in C run all of the program then. So ending
   the program there only ends that, as it did in the original.

   For other requests there are places, which are in the heap where the program can reach them.
   Acorn: 0BBE1 */
result_t running_call_condition_handler(address_t handler, uint32_t request, uint32_t reason,
                                        struct environment *place, struct environment *cause)
{
    if (request == CONDITION_START || request == CONDITION_STOP) {
        const struct notice notice = {handler, request, reason};

        return running_protect(give_notice, &notice);
    }
    const uint32_t arguments[] = {
        request,
        reason,
        ADDRESS_OF(place),
        cause ? ADDRESS_OF(cause) : 0,
    };

    return (result_t)running_call(handler, arguments, 4, LEVEL_HANDLER);
}

/* The handler can change where the program goes on. The place may be out of its reach, so it gets a
   copy on its stack. Acorn: 0BD2D */
void running_call_event_handler(address_t handler, const uint32_t *data, uint32_t handle,
                                struct environment *interrupted)
{
    const uint32_t sp = running_cpu.sp;
    const address_t place = running_push(interrupted, sizeof *interrupted);
    const uint32_t arguments[] = {data[0], data[1], data[2], handle, place};

    (void)running_call(handler, arguments, 5, LEVEL_HANDLER);
    *interrupted = *(const struct environment *)AT(place);
    running_cpu.sp = sp;
}
