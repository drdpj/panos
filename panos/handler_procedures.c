/* Handler: the procedures that are called for events. From Panos 1.40, module 32. */
#include "handler_private.h"
#include "machine.h"

/* ---- Declaring them ---- */

/* Gives back all the handlers of an event. Acorn: 0D32D */
static void remove_all(struct event *event)
{
    address_t last = event->last;
    address_t next = last;

    while (next != NIL) {
        address_t address = next;
        const struct event_handler *handler = AT(address);

        next = handler->next == last ? NIL : handler->next;
        (void)Store_SystemDeallocate(address);
    }
    event->last = NIL;
}

/* Puts a handler in the circle, after the last. Acorn: 0D44D, 0D472 */
static void add(struct event *event, address_t address, bool becomes_last)
{
    struct event_handler *new = AT(address);

    if (event->last == NIL) {
        new->next = address;
        event->last = address;
        return;
    }
    struct event_handler *last = AT(event->last);
    new->next = last->next;
    last->next = address;
    if (becomes_last) {
        event->last = address;
    }
}

/* Has a procedure called for an event. It is given the number in "handle", so that one procedure
   can have several uses. FAULT: if the action is wrong, 12 bytes of store are lost. Acorn: 0D60D */
result_t Handler_DeclareEventHandler(address_t handler, uint32_t event, uint32_t action,
                                     uint32_t handle)
{
    uint32_t number = 0;
    address_t address;
    result_t result = Handler_EventNumber(&number, event);

    if (result < 0) {
        return result;
    }
    result = Store_SystemAllocateHere(&address, sizeof(struct event_handler));
    if (result < 0) {
        return Handler_ThroughHandler(result);
    }
    struct event_handler *new = AT(address);
    new->handler = handler;
    new->handle = handle;
    switch (action) {
    case HANDLERS_ADD_LAST:
        add(Handler_Event(number), address, true);
        return 0;
    case HANDLERS_ADD_FIRST:
        add(Handler_Event(number), address, false);
        return 0;
    case HANDLERS_REPLACE:
        remove_all(Handler_Event(number));
        add(Handler_Event(number), address, false);
        return 0;
    default:
        return Handler_EventError(EVENT_BAD_ACTION);
    }
}

/* Takes one handler out of the circle, and gives back its store. "before" is the one before it. */
static void remove(struct event *event, address_t before, address_t address)
{
    if (before == address) {
        event->last = NIL;
    } else {
        ((struct event_handler *)AT(before))->next =
            ((const struct event_handler *)AT(address))->next;
        if (event->last == address) {
            event->last = before;
        }
    }
    (void)Store_SystemDeallocate(address);
}

/* Acorn: 0D6AD */
result_t Handler_RemoveEventHandler(address_t handler, uint32_t event, uint32_t handle)
{
    uint32_t number = 0;
    result_t result = Handler_EventNumber(&number, event);

    if (result < 0) {
        return result;
    }
    address_t last = Handler_Event(number)->last;
    address_t before = last;
    while (before != NIL) {
        address_t address = ((const struct event_handler *)AT(before))->next;
        const struct event_handler *found = AT(address);

        if (found->handler == handler && found->handle == handle) {
            remove(Handler_Event(number), before, address);
            return 0;
        }
        before = address != last ? address : NIL;
    }
    return Handler_EventError(EVENT_NO_HANDLER);
}

/* ---- Calling them ---- */

/* Calls all the handlers of an event, from the first to the last. */
static void call_handlers(uint32_t event, const uint32_t *data, struct environment *interrupted)
{
    address_t last = Handler_Event(event)->last;
    address_t address = last;

    if (last == NIL) {
        return;
    }
    do {
        address = ((const struct event_handler *)AT(address))->next;
        const struct event_handler *handler = AT(address);

        program_runner->call_event_handler(handler->handler, data, handler->handle, interrupted);
    } while (address != last);
}

/* Deals with the events that have happened, until there are no more. One that is signalled as an
   error ends the program.
   DIFFERENT: the original never returns, and waits for the next event. Acorn: 0D97F */
void Handler_ServeEvents(struct environment *interrupted)
{
    uint32_t event;
    uint32_t data[3];

    for (;;) {
        handler_in_event = false;
        uint32_t enabled = Handler_Frame()->enabled;
        if (handler_event_waiting != 0) {
            Handler_Abandon(Handler_WaitingEventError());
        }
        if (!program_runner->next_event(&event, data, interrupted)) {
            return;
        }
        /* NOLINTNEXTLINE(readability-suspicious-call-argument): they are in the right order */
        if (!Handler_HasEvent(enabled, event)) {
            continue;
        }
        if (Handler_HasEvent(Handler_Frame()->signalled, event)) {
            Handler_KeepEvent(event);
            Handler_Abandon(Handler_WaitingEventError());
        }
        handler_in_event = true;
        call_handlers(event, data, interrupted);
    }
}
