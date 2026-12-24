/* Runs programs, for Handler. There are two kinds. Panos's own are 32016 code, which programs/ runs
   with an interpreter. The prompt's commands are C, a part of the system. This runs those, and
   chooses between the two.

   Each command runs as a program of its own, in one module. So an error that it signals, an
   exception of the processor, or Escape ends the command and not Panos. A command is told about
   events only when it is safe: between commands, and while Panos waits for a key. */
#include "programs.h"
#include "../io/io_keyboard.h"
#include "../native/run.h"
#include "../panos/handler_private.h"
#include "../panos/program.h"
#include "../programs/running.h"

enum {
    EVENT_STACK_WORDS = 256, /* nothing uses it here */
    MOST_PROCEDURES = 8,
};

/* ---- Procedures ---- */

/* The program that is running. Another can run inside it, and then this is kept. */
struct running {
    bool any;
    uint32_t procedure_count;
    const struct program *told;
};

static struct running current;

/* The address of a program's procedure has its module in it, but a C procedure's doesn't. So these
   are given numbers, with the module of the commands. */
static uintptr_t procedures[MOST_PROCEDURES];

static address_t add_procedure(uintptr_t procedure)
{
    if (current.procedure_count == MOST_PROCEDURES) {
        return NIL;
    }
    procedures[current.procedure_count] = procedure;
    current.procedure_count++;
    return PROGRAMS_MODULE | current.procedure_count << 16;
}

static bool is_of_command(address_t address)
{
    return (address & 0xFFFF) == PROGRAMS_MODULE;
}

static uintptr_t find_procedure(address_t address)
{
    return procedures[(address >> 16) - 1];
}

result_t programs_declare_condition_handler(condition_handler_t handler)
{
    return Handler_DeclareConditionHandler(add_procedure((uintptr_t)handler), PROGRAMS_MODULE);
}

result_t programs_declare_event_handler(event_handler_t handler, uint32_t event)
{
    return Handler_DeclareEventHandler(add_procedure((uintptr_t)handler), event, HANDLERS_ADD_LAST,
                                       0);
}

address_t programs_declare_procedure(void (*procedure)(void))
{
    return add_procedure((uintptr_t)procedure);
}

static result_t call_condition_handler(address_t handler, uint32_t request, uint32_t reason,
                                       struct environment *place, struct environment *cause)
{
    if (!is_of_command(handler)) {
        return running_call_condition_handler(handler, request, reason, place, cause);
    }
    return ((condition_handler_t)find_procedure(handler))(request, reason, place, cause);
}

static void call_procedure(address_t procedure)
{
    if (!is_of_command(procedure)) {
        running_call_procedure(procedure);
        return;
    }
    ((void (*)(void))find_procedure(procedure))();
}

static void call_event_handler(address_t handler, const uint32_t *data, uint32_t handle,
                               struct environment *interrupted)
{
    if (!is_of_command(handler)) {
        running_call_event_handler(handler, data, handle, interrupted);
        return;
    }
    ((event_handler_t)find_procedure(handler))(data);
}

/* ---- Places ---- */

/* Gets the place in a command that called one of Panos's X procedures. That called
   Handler_SystemSignal in tests/stand_ins.c, which called the one in panos/handler.c, which called
   this. build.sh has the compiler keep all of these on the stack. If the machine can't look there,
   nothing is known but the module. */
static void get_caller(struct environment *place, uint32_t arguments)
{
    enum {
        PROCEDURES_BETWEEN = 3,
    };
    const struct environment nothing = {.module = PROGRAMS_MODULE};

    if (running_is_active()) {
        running_get_caller(place, arguments);
        return;
    }
    *place = nothing;
    if (hardware_find_caller(place, __builtin_frame_address(0), PROCEDURES_BETWEEN)) {
        place->valid = PROGRAMS_KNOWN;
        place->sp += 4 * arguments;
    }
}

/* Where a command was when the processor found something wrong, while that is dealt with. */
static struct environment *exception;

bool system_exception(uint32_t trap, struct environment *place)
{
    if (!programs_running()) {
        return false;
    }
    place->valid = PROGRAMS_KNOWN;
    place->module = PROGRAMS_MODULE;
    exception = place;
    hardware_allow_interrupts(); /* the report goes to the screen, which can take some time */
    Handler_Signalled(PANOS_ERROR(0, trap), place);
    exception = 0;
    return true;
}

/* A native program may never ask Panos for anything, so Escape stops it here. */
uintptr_t system_after_interrupt(uintptr_t place)
{
    return native_interrupted(place);
}

/* A program goes on from another place than where it called Panos. After an exception, a condition
   handler can change where a command goes on, and its registers. After an X procedure it goes on
   from there. */
static void resume(const struct environment *place)
{
    if (running_is_active()) {
        running_resume(place);
    } else if (exception) {
        *exception = *place;
    }
}

/* ---- Running ---- */

bool programs_running(void)
{
    return current.any;
}

static void end(result_t error)
{
    exception = 0; /* it won't go on from there */
    running_end(error);
}

/* A command, and what was typed after it. */
struct command {
    void (*procedure)(const char *argument);
    const char *argument;
};

static result_t obey_command(const void *argument)
{
    const struct command *command = argument;

    command->procedure(command->argument);
    return 0;
}

/* Runs a command as a program. Returns 0, or the error that ended it.

   The frame that Handler gives a program would go with the program's store. But some commands leave
   store behind for others on purpose, so only the frame is given back. */
result_t programs_run(void (*procedure)(const char *argument), const char *argument)
{
    const struct command command = {procedure, argument};
    const struct running caller = current;
    const struct program program = {
        .name = "Prompt",
        .name_length = 6,
        .file_name = "Prompt",
        .file_name_length = 6,
        .arguments = argument,
        .arguments_length = String_LengthS(argument),
    };
    result_t result = Handler_PushEnvironment();

    if (result < 0) {
        return result;
    }
    address_t frame = ADDRESS_OF(Handler_Frame());
    for (uint32_t event = 0; event <= EVENT_USER; event++) {
        (void)Handler_SetEventStatus(event, event == EVENT_ESCAPE ? EVENT_SIGNALLED : EVENT_OFF);
    }
    (void)Handler_SetEventStatus(EVENT_LOST, EVENT_OFF);
    (void)Handler_SetEventStatus(EVENT_OTHER, EVENT_OFF);

    current.told = program_running;
    program_running = &program;
    current.any = true;
    result = running_protect(obey_command, &command);
    program_running = current.told;
    if (handler_event_waiting != 0) {
        result = Handler_WaitingEventError();
    }
    (void)Handler_DeclareConditionHandler(0, PROGRAMS_MODULE);
    current = caller;
    Handler_PopEnvironment();
    (void)Store_SystemDeallocate(frame);
    return result;
}

/* A program that is a part of Panos. An error that it signals ends it, as with the others. */
static result_t run_protected(result_t (*procedure)(const void *argument), const void *argument)
{
    const struct running caller = current;

    current.any = true;
    const result_t result = running_protect(procedure, argument);
    current = caller;
    return result;
}

/* A program in 32016 code. */
static result_t run_program(address_t entry, const struct program_request *request)
{
    const struct running caller = current;

    current.any = true;
    const result_t result = running_run_program(entry, request);
    current = caller;
    return result;
}

/* ---- Starting ---- */

static void use_event_stack(address_t address, uint32_t words)
{
    (void)address;
    (void)words;
}

/* Something may have happened that a program in 32016 code should know about. */
static void serve_events(struct environment *place)
{
    if (handler_event_waiting != 0 || programs_event_is_queued()) {
        Handler_ServeEvents(place);
    }
}

/* The heap and the messages must be ready. */
void programs_start(void)
{
    static struct program_runner runner = {
        .module = programs_module,
        .is_address = programs_is_address,
        .get_caller = get_caller,
        .resume = resume,
        .end = end,
        .call_condition_handler = call_condition_handler,
        .call_event_handler = call_event_handler,
        .run_program = run_program,
        .call_procedure = call_procedure,
        .own_procedure = running_own_procedure,
        .run_protected = run_protected,
        .set_event = programs_set_event,
        .enabled_events = programs_enabled_events,
        .signalled_events = programs_signalled_events,
        .forget_events = programs_forget_events,
        .next_event = programs_next_event,
        .use_event_stack = use_event_stack,
    };

    programs_start_module();
    running_start();
    running_serve_events = serve_events;
    io_event = programs_event;
    io_waiting = programs_serve_events;
    runner.panos_module = running_panos_module;
    program_runner = &runner;
    Handler_Start();
    Handler_Initialise(EVENT_STACK_WORDS);
}
