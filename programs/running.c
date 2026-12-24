/* Running programs in 32016 code: starting and ending them, and calling their procedures. */
#include "running.h"
#include "running_private.h"

enum {
    SLICE = 2000, /* how many instructions to obey before looking for events */
    STACK_ALIGNMENT = 4,
    LOWEST_CODE = 0x1000, /* there is none below this */
};

struct cpu running_cpu;
bool running_resumed;
void (*running_serve_events)(struct environment *place);

/* What is kept while a program of any kind runs another. */
struct running {
    void *way_out[5]; /* for the compiler's own setjmp */
    bool active;      /* it is in 32016 code */
    enum running_level level;
};

static struct running current;
static result_t ending;

bool running_is_active(void)
{
    return current.active;
}

/* Acorn's 32016 reached the BBC Micro through a chip called the Tube, whose registers were at the
   end of memory. Edit writes its text straight to one of them, which is quicker than asking Panos.
   The others are for a conversation that only Pandora had, so nothing uses them here. */
static void write_tube(uint32_t number, uint32_t value)
{
    enum {
        CHARACTERS = 2,
    };

    if (number == CHARACTERS) {
        Machine_WriteChar((uint8_t)value);
    }
}

void running_set_stack(address_t top)
{
    const uint8_t ready = 0x40; /* there is room for another character */

    running_cpu.memory = AT(0);
    running_cpu.sp = top;
    *(uint8_t *)AT(CPU_REGISTERS) = ready;
    running_cpu.write_register = write_tube;
}

address_t running_stack_pointer(void)
{
    return running_cpu.sp & CPU_ADDRESS_BITS;
}

/* ---- Ending ---- */

result_t running_protect(result_t (*procedure)(const void *argument), const void *argument)
{
    const struct running caller = current;
    const struct cpu cpu = running_cpu;
    const bool resumed = running_resumed;
    result_t result;

    current.active = false;
    current.level = LEVEL_PROGRAM;
    if (__builtin_setjmp(current.way_out) == 0) {
        result = procedure(argument);
    } else {
        result = ending;
    }
    current = caller;
    running_cpu = cpu;
    running_resumed = resumed;
    return result;
}

void running_end(result_t error)
{
    ending = error;
    __builtin_longjmp(current.way_out, 1);
}

/* ---- Obeying instructions ---- */

/* Deals with events, if the program can be told about them now. One that is signalled as an error
   ends the program whatever it is doing. */
static void look_for_events(void)
{
    struct environment place;

    if (!running_serve_events || (current.level != LEVEL_PROGRAM && handler_event_waiting == 0)) {
        return;
    }
    running_get_place(&place);
    running_serve_events(&place);
    running_resume(&place);
}

/* The number of a supervisor call is in the byte after the instruction. */
static uint32_t supervisor_call_number(void)
{
    return cpu_load(&running_cpu, running_cpu.pc + 1) & 0xFF;
}

/* Obeys instructions until a procedure that Panos called returns. If a program gets lost, it often
   ends up at the start of memory. Acorn's soon came to something that wasn't an instruction. Here
   it is all 0, which is an instruction that does little, so this looks for that too. */
static void obey(void)
{
    for (;;) {
        enum cpu_trap trap = cpu_run(&running_cpu, SLICE);

        if (trap == CPU_NO_TRAP && running_cpu.pc < LOWEST_CODE) {
            trap = CPU_UNDEFINED;
        }
        if (trap == CPU_NO_TRAP) {
            look_for_events();
            continue;
        }
        if (trap != CPU_SUPERVISOR_CALL) {
            running_exception(trap);
            continue;
        }
        const uint32_t number = supervisor_call_number();
        if (running_cpu.module != running_panos_module) {
            running_supervisor_call(number);
        } else if (number == CALL_RETURN) {
            return;
        } else if (number == CALL_OWN) {
            running_call_own();
        } else {
            running_call_panos();
        }
    }
}

/* ---- Calling ---- */

address_t running_push(const void *from, uint32_t size)
{
    const uint8_t *bytes = from;

    running_cpu.sp = (running_cpu.sp - size) & ~(uint32_t)(STACK_ALIGNMENT - 1);
    uint8_t *to = AT(running_stack_pointer());
    for (uint32_t i = 0; bytes && i < size; i++) {
        to[i] = bytes[i];
    }
    return running_stack_pointer();
}

address_t running_push_text(const char *text, uint32_t length)
{
    const address_t address = running_push(0, length + 1);
    char *to = AT(address);

    for (uint32_t i = 0; i < length; i++) {
        to[i] = text[i];
    }
    to[length] = 0;
    return address;
}

uint32_t running_call(address_t procedure, const uint32_t *arguments, uint32_t count,
                      enum running_level level)
{
    const struct running caller = current;
    const struct cpu cpu = running_cpu;
    const bool resumed = running_resumed;

    current.active = true;
    current.level = level;
    (void)running_push(0, 0);
    for (uint32_t i = count; i > 0; i--) {
        cpu_push(&running_cpu, arguments[i - 1]);
    }
    running_cpu.module = running_panos_module;
    running_cpu.next = running_return_address;
    running_cpu.fp = 0;
    cpu_call(&running_cpu, procedure);
    running_cpu.pc = running_cpu.next;
    obey();
    const uint32_t result = running_cpu.r[0];
    running_cpu = cpu;
    running_resumed = resumed;
    current = caller;
    return result;
}

void running_call_procedure(address_t procedure)
{
    (void)running_call(procedure, 0, 0, LEVEL_PROCEDURE);
}

/* ---- Programs ---- */

/* What a program begins with: its procedure, and three texts. They are its arguments, its name and
   the name of its file. */
struct start {
    address_t entry;
    uint32_t arguments[6];
};

static result_t start_program(const void *argument)
{
    const struct start *start = argument;

    running_cpu.psr = CPU_USER | CPU_USER_STACK;
    running_cpu.fsr = 0;
    return (result_t)running_call(start->entry, start->arguments, 6, LEVEL_PROGRAM);
}

/* Acorn: 0B9D3 */
result_t running_run_program(address_t entry, const struct program_request *request)
{
    const struct cpu cpu = running_cpu;
    const uint32_t file_length = String_LengthC(request->file.text, request->file.count);
    const uint32_t name_length = String_LengthC(request->name.text, request->name.count);
    const uint32_t length = String_LengthC(request->arguments.text, request->arguments.count);
    const struct start start = {
        .entry = entry,
        .arguments =
            {
                running_push_text(request->arguments.text, length),
                length,
                running_push_text(request->name.text, name_length),
                name_length,
                running_push_text(request->file.text, file_length),
                file_length,
            },
    };
    result_t result = running_protect(start_program, &start);

    running_cpu = cpu;
    return result;
}
