/* Handler: the variables that events change. From Panos 1.40, module 32 (0D497 to 0D5E9). */
#include "handler_private.h"
#include "machine.h"

/* Acorn: 0D497 */
static result_t check_address(address_t address)
{
    return program_runner->is_address(address) && address % 4 == 0
               ? 0
               : Handler_EventError(EVENT_BAD_ADDRESS);
}

/* Each event can set two variables, and count in two. Each of these looks at both places for one
   that has "address", which can be that of handler_unused. */
static result_t find_set(const struct event *event, address_t address)
{
    if (event->set[0].address == address) {
        return 0;
    }
    return event->set[1].address == address ? 1 : -1;
}

static result_t find_count(const struct event *event, address_t address)
{
    if (event->count[0] == address) {
        return 0;
    }
    return event->count[1] == address ? 1 : -1;
}

static result_t set(struct event *event, address_t from, address_t to, uint32_t value)
{
    result_t place = find_set(event, from);

    if (place >= 0) {
        event->set[place].address = to;
        event->set[place].value = value;
    }
    return place;
}

/* The value stays as it was, though nothing uses it now. */
static result_t unset(struct event *event, address_t from, address_t to)
{
    result_t place = find_set(event, from);

    if (place >= 0) {
        event->set[place].address = to;
    }
    return place;
}

static result_t count(struct event *event, address_t from, address_t to)
{
    result_t place = find_count(event, from);

    if (place >= 0) {
        event->count[place] = to;
    }
    return place;
}

/* Gets a count, and takes that many away. An event can happen between, and isn't lost. The most
   that it can return is 7FFFFFFF, as a higher number would be an error. */
static result_t take(const struct event *event, address_t address)
{
    if (find_count(event, address) < 0) {
        return Handler_EventError(EVENT_NO_VARIABLE);
    }
    uint32_t *counter = AT(address);
    uint32_t taken = *counter > INT32_MAX ? INT32_MAX : *counter;
    *counter -= taken;
    return (result_t)taken;
}

/* Has an event change a variable, or stops that. Returns the count for VARIABLE_TAKE.
   FAULT: a wrong action is noticed only after the address has been checked. Acorn: 0D4BC */
result_t Handler_ControlEventVariable(uint32_t event, uint32_t action, address_t variable,
                                      uint32_t value)
{
    const address_t unused = ADDRESS_OF(&handler_unused);
    uint32_t number = 0;
    result_t result = Handler_EventNumber(&number, event);

    if (result >= 0) {
        result = check_address(variable);
    }
    if (result < 0) {
        return result;
    }
    struct event *wanted = Handler_Event(number);
    switch (action) {
    case VARIABLE_SET:
        result = set(wanted, unused, variable, value);
        return result < 0 ? Handler_EventError(EVENT_TOO_MANY_VARIABLES) : 0;
    case VARIABLE_COUNT:
        result = count(wanted, unused, variable);
        return result < 0 ? Handler_EventError(EVENT_TOO_MANY_VARIABLES) : 0;
    case VARIABLE_UNSET:
        result = unset(wanted, variable, unused);
        return result < 0 ? Handler_EventError(EVENT_NO_VARIABLE) : 0;
    case VARIABLE_UNCOUNT:
        result = count(wanted, variable, unused);
        return result < 0 ? Handler_EventError(EVENT_NO_VARIABLE) : 0;
    case VARIABLE_TAKE:
        return take(wanted, variable);
    default:
        return Handler_EventError(EVENT_BAD_ACTION);
    }
}
