/* The programs for the recorded calls of Handler. handler_original.py has the same. They are only
   modules, and condition handlers that do what the recording says. What they are asked is
   recorded. */
#include "calls.h"

enum {
    FIRST_MODULE = 0x9000,
    MODULE_COUNT = 8,
    PANOS_MODULE = 0x81C0,
    MOST_POLICIES = 32,
    MOST_EVENTS = 8,
    LOWEST_UNREACHABLE = 0x1000000, /* a 32016 has addresses of 24 bits */
    AFTER_PANOS = 0x1234,
    LEAVE = 99,    /* what a handler returns if it is never to come back */
    GOOD = 0x600D, /* what a handler puts in a register if it has dealt with an error */
};

/* What a condition handler returns for a request. */
struct policy {
    address_t handler;
    uint32_t request;
    uint32_t result;
};

/* A module, and the one that called it. */
struct test_module {
    struct module module;
    uint32_t caller;
    address_t caller_pc;
    uint32_t order; /* the newest has the highest. 0 for none */
};

static struct test_module modules[MODULE_COUNT];
static uint32_t newest;
static struct policy policies[MOST_POLICIES];
static uint32_t policy_count;
static uint32_t happened[MOST_EVENTS][4];
static uint32_t next_happened;
static uint32_t happened_count;
static uint32_t enabled;
static uint32_t signalled;

static void record_word(uint32_t word)
{
    for (int i = 0; i < 4; i++) {
        calls_write((uint8_t)(word >> (8 * i)));
    }
}

/* ---- Modules ---- */

static bool is_address(address_t address)
{
    return address != 0 && address < LOWEST_UNREACHABLE;
}

static struct test_module *test_module(uint32_t number)
{
    uint32_t index = (number - FIRST_MODULE) / 16;

    return number % 16 == 0 && index < MODULE_COUNT ? &modules[index] : 0;
}

static const struct module *find_module(uint32_t number)
{
    static const struct module panos = {0x20000, 0x20000, 0x20000};
    const struct test_module *found = test_module(number);

    if (number == PANOS_MODULE) {
        return &panos;
    }
    if (!found || !is_address(found->module.links) || found->module.links % 4 != 0 ||
        !is_address(found->module.data) || !is_address(found->module.code)) {
        return 0;
    }
    return &found->module;
}

/* The Loader has the newest first. */
void calls_for_each_module(void (*procedure)(uint32_t module, void *argument), void *argument)
{
    for (uint32_t order = newest; order > 0; order--) {
        for (uint32_t i = 0; i < MODULE_COUNT; i++) {
            if (modules[i].order == order) {
                procedure(FIRST_MODULE + (16 * i), argument);
            }
        }
    }
}

/* ---- Condition handlers ---- */

static result_t policy_for(address_t handler, uint32_t request)
{
    for (uint32_t i = policy_count; i > 0; i--) {
        if (policies[i - 1].handler == handler && policies[i - 1].request == request) {
            return (result_t)policies[i - 1].result;
        }
    }
    return 0;
}

static void go_to_caller(struct environment *place)
{
    const struct test_module *module = test_module(place->module);

    if (module && module->caller != 0) {
        place->module = module->caller;
        place->pc = module->caller_pc;
    } else {
        place->module = PANOS_MODULE;
        place->pc = AFTER_PANOS;
    }
}

static result_t call_condition_handler(address_t handler, uint32_t request, uint32_t reason,
                                       struct environment *place, struct environment *cause)
{
    if (!place) {
        return calls_tell_module(handler, request, reason);
    }
    result_t result = policy_for(handler, request);

    calls_write('H');
    record_word(handler);
    record_word(request);
    record_word(reason);
    record_word(cause ? ADDRESS_OF(cause) : NIL);
    record_word(place->module);
    record_word(place->pc);
    if (result == LEAVE) {
        calls_leave();
    }
    if (result == 1 && request == CONDITION_UNWIND) {
        go_to_caller(place);
    }
    if (cause && result == 1 &&
        (request == CONDITION_SIGNAL || request == CONDITION_SIGNAL_PASSED_ON)) {
        cause->r[0] = GOOD;
    }
    return result;
}

/* ---- Events ---- */

static void call_event_handler(address_t handler, const uint32_t *data, uint32_t handle,
                               struct environment *interrupted)
{
    (void)interrupted;
    calls_write('P');
    record_word(handler);
    for (int i = 0; i < 3; i++) {
        record_word(data[i]);
    }
    record_word(handle);
}

/* Those of Panos itself are called. */
static address_t own[4];
static uint32_t own_count;

static address_t own_procedure(void (*procedure)(void))
{
    own[own_count % 4] = ADDRESS_OF(procedure);
    own_count++;
    return ADDRESS_OF(procedure);
}

static void call_procedure(address_t procedure)
{
    for (int i = 0; i < 4; i++) {
        if (own[i] == procedure) {
            ((void (*)(void))AT(procedure))();
            return;
        }
    }
    calls_write('X');
    record_word(procedure);
}

static void set_event(uint32_t event, uint32_t status)
{
    calls_write('S');
    calls_write((uint8_t)event);
    calls_write((uint8_t)status);
    enabled &= ~(1u << event);
    signalled &= ~(1u << event);
    enabled |= (uint32_t)(status > 0) << event;
    signalled |= (uint32_t)(status == EVENT_SIGNALLED) << event;
}

static uint32_t enabled_events(void)
{
    return enabled;
}

static uint32_t signalled_events(void)
{
    return signalled;
}

static void forget_events(uint32_t events)
{
    calls_write('F');
    record_word(events);
}

static bool next_event(uint32_t *event, uint32_t *data, struct environment *interrupted)
{
    (void)interrupted;
    if (next_happened == happened_count) {
        return false;
    }
    const uint32_t *next = happened[next_happened];
    next_happened++;
    *event = next[0];
    for (int i = 0; i < 3; i++) {
        data[i] = next[i + 1];
    }
    return true;
}

static void use_event_stack(address_t address, uint32_t words)
{
    (void)address;
    calls_write('Q');
    record_word(words);
}

/* ---- The recording ---- */

const struct program_runner calls_programs = {
    .module = find_module,
    .panos_module = PANOS_MODULE,
    .is_address = is_address,
    .resume = calls_resume,
    .end = calls_end,
    .call_condition_handler = call_condition_handler,
    .call_event_handler = call_event_handler,
    .run_program = calls_run_program,
    .call_procedure = call_procedure,
    .own_procedure = own_procedure,
    .run_protected = calls_run_protected,
    .set_event = set_event,
    .enabled_events = enabled_events,
    .signalled_events = signalled_events,
    .forget_events = forget_events,
    .next_event = next_event,
    .use_event_stack = use_event_stack,
};

void calls_forget_programs(void)
{
    const struct test_module nothing = {.order = 0};

    for (uint32_t i = 0; i < MODULE_COUNT; i++) {
        modules[i] = nothing;
    }
    newest = 0;
    policy_count = 0;
    next_happened = 0;
    happened_count = 0;
    enabled = 0;
    signalled = 0;
    handler_unused = 0;
    Handler_Start();
}

static void set_module(const uint32_t *arguments)
{
    struct test_module *module = test_module(arguments[0]);

    newest++;
    module->module.data = arguments[1];
    module->module.links = arguments[2];
    module->module.code = arguments[3];
    module->order = newest;
}

static void add_event(const uint32_t *arguments)
{
    if (next_happened == happened_count) {
        next_happened = 0;
        happened_count = 0;
    }
    for (int i = 0; i < 4; i++) {
        happened[happened_count][i] = arguments[i];
    }
    happened_count++;
}

/* Sets something about the programs. Returns false if the recording isn't about this. */
bool calls_set_programs(const struct call *call)
{
    const uint32_t *a = call->arguments;
    const struct policy policy = {a[0], a[1], a[2]};

    switch (call->procedure) {
    case P_MODULE:
        set_module(a);
        return true;
    case P_POLICY:
        policies[policy_count] = policy;
        policy_count++;
        return true;
    case P_CALLER:
        test_module(a[0])->caller = a[1];
        test_module(a[0])->caller_pc = a[2];
        return true;
    case P_HAPPENED:
        add_event(a);
        return true;
    case P_IN_EVENT:
        handler_in_event = a[0] != 0;
        return true;
    default:
        return false;
    }
}
