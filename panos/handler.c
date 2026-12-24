/* Handler: errors that are signalled. From Panos 1.40, modules 32 (0C7F8 to 0D1B8) and 28.

     handler.c            this file
     handler_report.c     reporting an error that no program dealt with
     handler_modules.c    what modules say about themselves
     handler_events.c     events
     handler_procedures.c the procedures that are called for them
     handler_variables.c  the variables that events change
     handler_signal.c     the X versions, which signal errors
     error_output.c       writing to the error stream

   DIFFERENT: when a program is to go on, the original does not return from here. This does, and
   then the program runner has been told where. */
#include "handler_private.h"
#include "machine.h"

/* An error's number says where its information is, or 0 if there is none. Here it says whether the
   error has been reported too: then these bits are cleared. */
enum {
    INFORMATION_BITS = 0x70000000,
};

const struct program_runner *program_runner;

static bool signalling;            /* an error is being dealt with */
static uint32_t environment_count; /* how many programs are running, one inside another */
static address_t place_address;    /* two environments, in the heap */
static address_t cause_address;

/* Acorn: part of 0C981 */
result_t Handler_Error(uint32_t code)
{
    return Error_WithText(FACILITY_CONDITION, code, "", 1);
}

/* ---- Ending the program ---- */

/* Ends the program with an error. If a signalled event is waiting, that is the error instead. This
   doesn't return. Acorn: 0C7F8 */
void Handler_Abandon(result_t error)
{
    static const char message[] = "Handler.Abandon fails";

    if (environment_count == 0) {
        Debug_Panic(message, sizeof message - 1);
        return;
    }
    handler_in_event = false;
    signalling = false;
    if (handler_event_waiting != 0) {
        error = Handler_WaitingEventError();
    }
    program_runner->end(error);
}

/* ---- Asking handlers ---- */

/* Asks a condition handler to do something. NIL is for a module without one. If the handler gives
   an error, the program ends. Acorn: 0C999, 0C875 */
static result_t ask(address_t handler, uint32_t request, uint32_t reason, struct environment *place,
                    struct environment *cause)
{
    if (handler == NIL) {
        return CONDITION_NOT_HANDLED;
    }
    result_t result =
        program_runner->call_condition_handler(handler, request, reason, place, cause);
    if (result < 0) {
        Handler_Abandon(result);
    }
    return result;
}

/* Changes a place to the one that called it. Returns false if that can't be done, or if it is Panos
   that called it. */
static bool unwind(address_t handler, struct environment *place)
{
    return ask(handler, CONDITION_UNWIND, 0, place, 0) == CONDITION_HANDLED &&
           place->module != program_runner->panos_module;
}

/* Asks the handler of the module where something happened, and then those that called it, until one
   does what was asked. Returns whether any did. */
static bool ask_all(uint32_t request, uint32_t reason, struct environment *cause)
{
    struct environment *place = AT(place_address);

    *place = *cause;
    address_t handler = Handler_ConditionHandlerOf(place);
    while (ask(handler, request, reason, place, cause) != CONDITION_HANDLED) {
        if (!unwind(handler, place)) {
            return false;
        }
        handler = Handler_ConditionHandlerOf(place);
        if (request == CONDITION_SIGNAL || request == CONDITION_DIAGNOSE) {
            request++; /* the same, passed on */
        }
    }
    return true;
}

/* For a program that is looking at an error itself. Acorn: 0D172 */
result_t Handler_CallHandler(uint32_t request, uint32_t reason, struct environment *place,
                             struct environment *cause)
{
    address_t handler = Handler_ConditionHandlerOf(place);

    if (request > CONDITION_OTHER) {
        request = CONDITION_OTHER;
    }
    if (handler == NIL) {
        return CONDITION_NOT_HANDLED;
    }
    return program_runner->call_condition_handler(handler, request, reason, place, cause);
}

/* ---- Reporting ---- */

/* Shows the error, or has the program show it. Acorn: 0CCE2 */
static void diagnose(result_t *error, struct environment *cause)
{
    if (ask_all(CONDITION_DIAGNOSE, (uint32_t)*error, cause) || Handler_Report(*error, cause)) {
        *error = (result_t)((uint32_t)*error & ~(uint32_t)INFORMATION_BITS);
    }
}

/* Has a module describe its variables, unless it has already. */
static void describe_module(address_t handler, struct environment *place)
{
    const struct module *module = program_runner->module(place->module);

    if (!module) {
        return;
    }
    address_t *described = Handler_ModuleDescribed(module);
    if (*described == 0) {
        (void)ask(handler, CONDITION_DESCRIBE_MODULE, 0, place, 0);
        *described = 1;
    }
}

/* Lists the calls that led to an error. Acorn: 0CE78 */
static void list_calls(const struct environment *cause)
{
    struct environment *place = AT(place_address);
    address_t handler;
    uint32_t depth = 0;

    *place = *cause;
    Handler_ForgetDescribed();
    do {
        handler = Handler_ConditionHandlerOf(place);
        if (ask(handler, CONDITION_DESCRIBE_FRAME, depth, place, 0) != CONDITION_HANDLED) {
            Handler_DescribeFrame(depth, place);
        }
        describe_module(handler, place);
        depth++;
    } while (place->module != program_runner->panos_module && unwind(handler, place));
}

/* ---- Signals ---- */

/* The program can go on, as one of its handlers has dealt with the error.
   FAULT: this should first check that the program counter, stack pointer, frame pointer and module
   are known, and give the error "Cannot resume program" if not. The original has the check, but its
   branch looks at flags that the instruction before it doesn't set, so it always goes on.
   Acorn: 0CF10 */
static void resume(const struct environment *place)
{
    signalling = false;
    program_runner->resume(place);
}

/* Deals with an error that a program has signalled, or one of the processor's. It returns only if
   the program is to go on. Acorn: 0CF34 */
void Handler_Signalled(result_t error, struct environment *cause)
{
    struct environment *cause_copy = AT(cause_address);

    if (handler_event_waiting != 0) {
        Handler_Abandon(Handler_WaitingEventError());
    }
    if (signalling) {
        Handler_Abandon(Handler_Error(HANDLER_IN_HANDLER));
    }
    signalling = true;
    if (handler_in_event) {
        Handler_Abandon(Handler_Error(HANDLER_IN_EVENT));
    }
    *cause_copy = *cause; /* a handler can change this one, to say where to go on */
    if (ask_all(CONDITION_SIGNAL, (uint32_t)error, cause_copy)) {
        resume(cause_copy);
        return;
    }
    if (((uint32_t)error & INFORMATION_BITS) != 0) {
        diagnose(&error, cause);
        list_calls(cause);
    }
    Handler_Abandon(error);
}

/* Signals an error to the program that called Panos. "arguments" is how many words of arguments the
   caller had. This returns only if the program has dealt with the error. Acorn: 0B1D4 */
void Handler_SystemSignal(result_t error, uint32_t arguments)
{
    struct environment caller;

    program_runner->get_caller(&caller, arguments);
    Handler_Signalled(error, &caller);
}

/* ---- Starting, and programs ---- */

static void allocate_environment(address_t *address)
{
    static const char module[] = "Handler";
    static const char cause[] = "workspace allocation failed";

    if (Store_SystemAllocate(address, sizeof(struct environment)) < 0) {
        Debug_InitialisationFails(module, sizeof module - 1, cause, sizeof cause - 1);
    }
}

/* Acorn: 0DA87, 0D0A8 */
void Handler_Initialise(uint32_t event_stack_words)
{
    Handler_InitialiseEvents(event_stack_words);
    allocate_environment(&place_address);
    allocate_environment(&cause_address);
    environment_count = 0;
    signalling = false;
}

/* A program is about to run. Acorn: 0DA98, 0D0E1 */
result_t Handler_PushEnvironment(void)
{
    result_t result = Handler_PushEvents();

    if (result < 0) {
        return result;
    }
    environment_count++;
    return 0;
}

/* A program has ended. Acorn: 0DABC, 0D0ED */
void Handler_PopEnvironment(void)
{
    static const char message[] = "Handler.PopEnvironmentX fails";

    if (environment_count == 0) {
        Debug_Panic(message, sizeof message - 1);
        return;
    }
    environment_count--;
    Handler_PopEvents();
}
