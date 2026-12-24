/* The commands of the small prompt. prompt.c lists them. */
#include "programs.h"
#include "prompt.h"

/* Reads a number from a string. If it isn't one, writes the error and returns false. */
static bool read_number(const char *s, uint32_t *number)
{
    result_t result = Convert_StringToCardinal(number, s, String_LengthS(s) + 1);

    if (result < 0) {
        prompt_put_error(result);
        return false;
    }
    return true;
}

void command_show_number(const char *argument)
{
    uint32_t number;

    if (read_number(argument, &number)) {
        prompt_put_number(number, 10);
        prompt_put_number(number, 16);
        prompt_put_number(number, 2);
        prompt_put("\n");
    }
}

void command_allocate(const char *argument)
{
    uint32_t size;
    address_t address;

    if (!read_number(argument, &size)) {
        return;
    }
    result_t result = Store_Allocate(&address, (int32_t)size);
    if (result < 0) {
        prompt_put_error(result);
        return;
    }
    prompt_put_number((uint32_t)result, 10);
    prompt_put_number(address, 16);
    prompt_put("\n");
}

void command_give_back(const char *argument)
{
    uint32_t address;

    if (!read_number(argument, &address)) {
        return;
    }
    result_t result = Store_Deallocate(address);
    if (result < 0) {
        prompt_put_error(result);
    } else {
        prompt_put("0\n");
    }
}

void command_describe_store(const char *argument)
{
    (void)argument;
    Store_DescribeUsedChain();
}

void command_join(const char *argument)
{
    static char *text;
    char *joined = text ? String_ConcatSS(text, argument) : String_CopySS(argument);

    String_Dispose(&text);
    text = joined;
    if (text) {
        prompt_put(text);
    }
    prompt_put("\n");
}

void command_show_keys(const char *argument)
{
    stream_t keyboard = IO_XFindInput("rawkb:", 7);
    result_t key;

    (void)argument;
    Handler_XSetEventStatus(EVENT_ESCAPE, EVENT_OFF); /* it is only a key here */
    do {
        key = IO_SReadByte(keyboard);
        if (key == PANOS_ERROR(FACILITY_IO, IO_ESCAPE)) {
            /* Nothing more can be read from a stream after an error. */
            IO_XCloseStream(keyboard);
            keyboard = IO_XFindInput("rawkb:", 7);
        }
        prompt_put_number((uint32_t)key, 10);
    } while (key != '\r');
    IO_XCloseStream(keyboard);
    prompt_put("\n");
}

/* Stops at anything that isn't a number or a space. */
static void write_numbers(stream_t stream, const char *argument)
{
    while (*argument) {
        uint32_t value = 0;

        while (*argument == ' ') {
            argument++;
        }
        for (; *argument >= '0' && *argument <= '9'; argument++) {
            value = (value * 10) + (uint32_t)(*argument - '0');
        }
        IO_SWriteByte(stream, value);
        if (*argument != ' ') {
            return;
        }
    }
}

void command_write_vdu(const char *argument)
{
    stream_t screen = IO_XFindOutput("rawvdu:", 8);

    write_numbers(screen, argument);
    IO_XCloseStream(screen);
}

void command_show_device(const char *argument)
{
    struct device_type type;
    result_t result = IO_DeviceType(&type, argument, String_LengthS(argument) + 1);

    if (result < 0) {
        prompt_put_error(result);
        return;
    }
    prompt_put_number(type.flags, 16);
    prompt_put_number(type.columns, 10);
    prompt_put_number(type.rows, 10);
    prompt_put("\n");
}

void command_type_stream(const char *argument)
{
    result_t stream = IO_FindInput(argument, String_LengthS(argument) + 1);

    if (stream < 0) {
        prompt_put_error(stream);
        return;
    }
    result_t c = IO_SReadByte((stream_t)stream);
    while (c >= 0) {
        IO_WriteByte((uint8_t)c);
        c = IO_SReadByte((stream_t)stream);
    }
    if (c != PANOS_ERROR(FACILITY_IO, IO_END_OF_FILE)) {
        prompt_put("\n");
        prompt_put_error(c);
    }
    if ((stream_t)stream == IO_XInputStream()) {
        /* This was "input:" or "output:", which are the prompt's own stream. */
        prompt_open_console((stream_t)stream);
    } else {
        IO_XCloseStream((stream_t)stream);
    }
}

/* ---- Commands for global strings ---- */

/* The argument is a name, a space, and the value. */
void command_set_string(const char *argument)
{
    uint32_t space = 0;

    if (!String_FindS(argument, ' ', &space)) {
        prompt_put("What value?\n");
        return;
    }

    const char *value = argument + space + 1;
    result_t result =
        GlobalString_SetGlobalString(argument, space, value, String_LengthS(value) + 1);
    if (result < 0) {
        prompt_put_error(result);
    }
}

void command_unset_string(const char *argument)
{
    result_t result = GlobalString_DeleteGlobalString(argument, String_LengthS(argument) + 1);

    if (result < 0) {
        prompt_put_error(result);
    }
}

void command_show_string(const char *argument)
{
    char value[256];
    uint32_t length;
    result_t result = GlobalString_GetGlobalString(value, sizeof value, &length, argument,
                                                   String_LengthS(argument) + 1);

    if (result < 0) {
        prompt_put_error(result);
        return;
    }
    prompt_put(value);
    prompt_put("\n");
}

void command_show_strings(const char *argument)
{
    char name[300];
    uint32_t length;

    (void)argument;
    for (uint32_t i = 0; GlobalString_GetGlobalStringName(name, sizeof name, &length, i) >= 0;
         i++) {
        prompt_put(name);
        prompt_put(" = ");
        command_show_string(name);
    }
}

void command_show_window(const char *argument)
{
    uint32_t x = 9; /* the bottom of the window. The next variable is its right */
    uint32_t y = 0;
    uint32_t carry;

    (void)argument;
    Machine_OSByte(160, &x, &y, &carry);
    prompt_put_number(x, 10);
    prompt_put_number(y, 10);
    prompt_put("\n");
}

/* ---- The clock ---- */

static void set_clock(const char *text)
{
    struct time_stamp stamp;
    result_t result = TimeAndDate_BinaryTimeOfTextualTime(&stamp, text, String_LengthS(text) + 1);

    if (result >= 0) {
        result = TimeAndDate_SetBinaryTime(&stamp);
    }
    if (result < 0) {
        prompt_put_error(result);
    }
}

/* The argument is empty, or a space and the new time. */
void command_clock(const char *argument)
{
    char text[24];
    uint32_t length;

    if (*argument == ' ') {
        set_clock(argument + 1);
        return;
    }
    result_t result = TimeAndDate_StandardTime(text, sizeof text, &length);
    if (result < 0) {
        prompt_put_error(result);
        return;
    }
    prompt_put(text);
    prompt_put("\n");
}
