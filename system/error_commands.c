/* The prompt's commands that try out Handler. prompt.c lists them. */
#include "../panos/machine.h"
#include "programs.h"
#include "prompt.h"

static bool get_number(const char *argument, uint32_t *number)
{
    result_t result = Convert_StringToCardinal(number, argument, String_LengthS(argument) + 1);

    if (result < 0) {
        prompt_put_error(result);
    }
    return result >= 0;
}

/* Signals an error, as Panos's X procedures do. Nothing deals with it, so the command ends. */
void command_signal(const char *argument)
{
    uint32_t number;

    if (get_number(argument, &number)) {
        Handler_SystemSignal((result_t)number, 1);
        prompt_put("the command went on\n");
    }
}

/* A condition handler that deals with everything. After an exception, going on from the same place
   would only do the same again, so it doesn't deal with those. */
static result_t catch(uint32_t request, uint32_t reason, struct environment *place,
                      struct environment *cause)
{
    (void)place;
    (void)cause;
    if (request != CONDITION_SIGNAL) {
        return CONDITION_NOT_HANDLED;
    }
    prompt_put("caught ");
    prompt_put_number(reason, 16);
    prompt_put("\n");
    return CONDITION_HANDLED;
}

void command_catch(const char *argument)
{
    (void)programs_declare_condition_handler(catch);
    command_signal(argument);
}

/* Does something that the processor can't. */
void command_crash(const char *argument)
{
    (void)argument;
    hardware_fail();
}

static void show_key(const uint32_t *data)
{
    prompt_put("key ");
    prompt_put_number(data[2], 10);
}

/* Shows the events for keys, until Return. In the end shows how many times the screen was drawn. */
void command_watch(const char *argument)
{
    static uint32_t frames;
    stream_t keyboard = IO_XFindInput("rawkb:", 7);
    result_t key = 0;

    (void)argument;
    frames = 0;
    (void)programs_declare_event_handler(show_key, EVENT_KEY);
    Handler_XControlEventVariable(EVENT_VSYNC, VARIABLE_COUNT, ADDRESS_OF(&frames), 0);
    Handler_XSetEventStatus(EVENT_KEY, EVENT_ON);
    Handler_XSetEventStatus(EVENT_VSYNC, EVENT_ON);
    while (key >= 0 && key != '\r') {
        key = IO_SReadByte(keyboard);
    }
    IO_XCloseStream(keyboard);
    prompt_put("\n");
    prompt_put_number(frames, 10);
    prompt_put("frames\n");
}
