/* Handler: events. From Panos 1.40, module 32 (0D1B9 to 0D4BA, 0D60D to 0D781 and 0D782 to 0DAF4).

   Inside Panos the events have the numbers 0 to 11. Each program has a frame that says what it
   wants done for each. The frames of programs that wait for another are behind it.

   When an event happens, Handler_EventHappened does what can be done at once. If there is more to
   do, Handler_ServeEvents does it later, in handler_procedures.c. */
#include "handler_private.h"
#include "machine.h"

enum {
    FEWEST_STACK_WORDS = 8,
    MOST_STACK_WORDS = 10000,
    EVENT_NAME_COUNT = 13,
};

/* Where an error says which interface it came from. */
enum {
    INTERFACE_BITS = 0x0FF00000,
    INTERFACE_SHIFT = 20,
};

uint32_t handler_event_waiting;
result_t handler_event_error;
uint32_t handler_unused;
struct event_frame handler_first_frame;
bool handler_in_event;

static address_t current_frame;
static uint32_t waiting_event; /* which one, if handler_event_waiting */

static struct event_frame *frame_at(address_t address)
{
    return AT(address);
}

/* The frame of the program that is running. */
struct event_frame *Handler_Frame(void)
{
    return frame_at(current_frame);
}

struct event *Handler_Event(uint32_t number)
{
    return &Handler_Frame()->events[number];
}

/* Is an event one of these? */
bool Handler_HasEvent(uint32_t events, uint32_t number)
{
    return (events >> number & 1) != 0;
}

/* ---- Errors ---- */

/* Acorn: 0D29C */
result_t Handler_EventError(uint32_t code)
{
    return Error_WithText(FACILITY_EVENT, code, "", 1);
}

/* Makes an error of Store look as if it came through Handler. Acorn: 0D276 */
result_t Handler_ThroughHandler(result_t error)
{
    return error >= 0 ? error
                      : (result_t)(((uint32_t)error & ~(uint32_t)INTERFACE_BITS) |
                                   ((uint32_t)FACILITY_EVENT << INTERFACE_SHIFT));
}

/* The error for the event that is waiting, with its name. Acorn: 0D8CD, 0DA09 */
result_t Handler_WaitingEventError(void)
{
    static const char *const names[EVENT_COUNT] = {
        "Buffer empty",  "Buffer full", "Key interrupt", "ADC done",
        "TV frame sync", "Timer done",  "Escape",        "RS423 error",
        "Net error",     "User event",  "Events lost",   "Other event",
    };
    static const char message[] = "Handler fatal event error";

    if (handler_event_waiting == 0) {
        Debug_Panic(message, sizeof message - 1);
    }
    return Error_WithText(FACILITY_EVENT, EVENT_FATAL, names[waiting_event], EVENT_NAME_COUNT);
}

/* Gets the number of an event inside Panos. Acorn: 0D2B3 */
result_t Handler_EventNumber(uint32_t *number, uint32_t event)
{
    if (event <= EVENT_USER) {
        *number = event;
    } else if (event == EVENT_LOST) {
        *number = 10;
    } else if (event == EVENT_OTHER) {
        *number = 11;
    } else {
        return Handler_EventError(EVENT_BAD_NUMBER);
    }
    return 0;
}

/* ---- Programs ---- */

/* Makes a frame where nothing is wanted. Acorn: 0D1B9 */
static void clear_events(struct event_frame *frame)
{
    const address_t unused = ADDRESS_OF(&handler_unused);
    const struct event nothing = {
        .last = NIL,
        .count = {unused, unused},
        .set = {{unused, 0}, {unused, 0}},
    };

    for (uint32_t i = 0; i < EVENT_COUNT; i++) {
        frame->events[i] = nothing;
    }
}

/* Acorn: 0DAC9 */
void Handler_Start(void)
{
    handler_event_waiting = 0;
    handler_event_error = Handler_EventError(EVENT_FATAL);
    handler_in_event = false;
}

/* Acorn: 0D201 */
void Handler_InitialiseEvents(uint32_t stack_words)
{
    static const char module[] = "Handler";
    static const char bad_size[] = "Event queue size outside bounds";
    static const char no_room[] = "event queue allocation failed";
    address_t stack = NIL;

    if (stack_words < FEWEST_STACK_WORDS || stack_words > MOST_STACK_WORDS) {
        Debug_InitialisationFails(module, sizeof module - 1, bad_size, sizeof bad_size - 1);
    }
    if (Store_SystemAllocate(&stack, (int32_t)(stack_words * 4)) < 0) {
        Debug_InitialisationFails(module, sizeof module - 1, no_room, sizeof no_room - 1);
    }
    handler_in_event = false;
    handler_first_frame.previous = NIL;
    handler_first_frame.signalled = 0;
    handler_first_frame.enabled = 0;
    clear_events(&handler_first_frame);
    current_frame = ADDRESS_OF(&handler_first_frame);
    program_runner->use_event_stack(stack, stack_words);
}

/* Gives a program its own frame. The status of each event stays as it was.
   FAULT: the frame's record of the status is not set, so until each status has been set again,
   Handler_EventStatus gives whatever was in the store. Acorn: 0D2F3 */
result_t Handler_PushEvents(void)
{
    address_t address;
    result_t result = Store_SystemAllocateHere(&address, sizeof(struct event_frame));

    if (result < 0) {
        return Handler_ThroughHandler(result);
    }
    clear_events(frame_at(address));
    frame_at(address)->previous = current_frame;
    Handler_Frame()->signalled = program_runner->signalled_events();
    Handler_Frame()->enabled = program_runner->enabled_events();
    current_frame = address;
    return 0;
}

/* Puts back the status of every event. Those that the program which ended would have dealt with,
   but this one wouldn't, are forgotten. */
static void restore_status(const struct event_frame *ended, const struct event_frame *frame)
{
    uint32_t forgotten = 0;

    for (uint32_t i = 0; i < EVENT_COUNT; i++) {
        if (Handler_HasEvent(frame->signalled, i)) {
            program_runner->set_event(i, EVENT_SIGNALLED);
            if (!Handler_HasEvent(ended->signalled, i)) {
                forgotten |= 1u << i;
            }
        } else if (Handler_HasEvent(frame->enabled, i)) {
            program_runner->set_event(i, EVENT_ON);
        } else {
            program_runner->set_event(i, EVENT_OFF);
            forgotten |= 1u << i;
        }
    }
    if (forgotten != 0) {
        program_runner->forget_events(forgotten);
    }
}

/* Goes back to the program before. If an event is waiting that isn't an error for it, does only
   what this program wants done for it. The frame goes with the rest of the ended program's store.
   Acorn: 0D35B */
void Handler_PopEvents(void)
{
    static const char message[] = "Handler.PopEnvironmentV fails";
    const struct event_frame *ended = Handler_Frame();

    if (ended->previous == NIL) {
        Debug_Panic(message, sizeof message - 1);
    }
    current_frame = ended->previous;
    const struct event_frame *frame = Handler_Frame();
    restore_status(ended, frame);
    if (handler_event_waiting != 0 && !Handler_HasEvent(frame->signalled, waiting_event)) {
        if (Handler_HasEvent(frame->enabled, waiting_event)) {
            const struct event *event = &frame->events[waiting_event];

            *(uint32_t *)AT(event->set[0].address) = event->set[0].value;
            *(uint32_t *)AT(event->set[1].address) = event->set[1].value;
        }
        handler_event_waiting = 0;
    }
    handler_in_event = false;
}

/* ---- Status ---- */

/* Acorn: 0D782 */
static uint32_t status_of(uint32_t number)
{
    const struct event_frame *frame = Handler_Frame();

    if (!Handler_HasEvent(frame->enabled, number)) {
        return EVENT_OFF;
    }
    return Handler_HasEvent(frame->signalled, number) ? EVENT_SIGNALLED : EVENT_ON;
}

/* Acorn: 0D7B3 */
result_t Handler_EventStatus(uint32_t event)
{
    uint32_t number = 0;
    result_t result = Handler_EventNumber(&number, event);

    return result < 0 ? result : (result_t)status_of(number);
}

/* Returns the old status. Acorn: 0D7E9 */
result_t Handler_SetEventStatus(uint32_t event, uint32_t status)
{
    struct event_frame *frame = Handler_Frame();
    uint32_t number = 0;
    result_t result = Handler_EventNumber(&number, event);

    if (result < 0) {
        return result;
    }
    if (status > EVENT_SIGNALLED) {
        return Handler_EventError(EVENT_BAD_STATUS);
    }
    uint32_t old_status = status_of(number);
    frame->enabled &= ~(1u << number);
    frame->signalled &= ~(1u << number);
    if (status != EVENT_OFF) {
        frame->enabled |= 1u << number;
    }
    if (status == EVENT_SIGNALLED) {
        frame->signalled |= 1u << number;
    }
    program_runner->set_event(number, status);
    return (result_t)old_status;
}

/* ---- When events happen ---- */

/* Keeps an event, for the next time that Panos looks whether one is waiting. */
void Handler_KeepEvent(uint32_t number)
{
    waiting_event = number;
    handler_event_waiting = 1;
}

/* An event has happened. This can be called in an interrupt. "event" is its number inside Panos.
   Returns whether Handler_ServeEvents should be called for it too. Acorn: 0D91D */
bool Handler_EventHappened(uint32_t event)
{
    const struct event_frame *frame = Handler_Frame();
    const struct event *wanted = &frame->events[event];
    bool signalled = false;

    if (Handler_HasEvent(frame->signalled, event) && handler_event_waiting == 0) {
        Handler_KeepEvent(event);
        signalled = true;
    }
    *(uint32_t *)AT(wanted->set[0].address) = wanted->set[0].value;
    *(uint32_t *)AT(wanted->set[1].address) = wanted->set[1].value;
    ++*(uint32_t *)AT(wanted->count[0]);
    ++*(uint32_t *)AT(wanted->count[1]);
    return signalled || wanted->last != NIL;
}
