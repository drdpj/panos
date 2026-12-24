/* The devices "lp:" and "printer:", and "rawlp:", which passes tabs on as they are. From
   Panos 1.40, module 43 (13BCC to 142DB). Only one stream can be open.

   DIFFERENT: the original can also find a printer on an Econet network, with a name such as
   "lp#Spool:". Here there is never a network, so that is the error for a printer that isn't found.
   Without the network's ROM in the BBC Micro, the original waits for ever for its answer. */
#include "port_devices.h"

enum {
    OSBYTE_VERSION = 0, /* called only to see if it fails, as it does after Escape */
    OSBYTE_SET_OUTPUT = 3,
    OUTPUT_AS_USUAL = 0,
    OUTPUT_WITHOUT_PRINTER = 4,
    OUTPUT_TO_PRINTER_ONLY = 26, /* not to the screen, nor to a file */
    VDU_PRINTER_ON = 2,
    VDU_PRINTER_OFF = 3,
    BUFFER_SIZE = 100,
    COUNT_BETWEEN_CHECKS = 20,
    PRINTER_NOT_FOUND = 36, /* an error of File */
    /* The device's type. */
    COLUMNS = 132,
    ROWS = 66,
};

static const char raw_name[] = "rawlp";

bool printer_is_added;

static struct {
    bool is_open;
    bool is_raw;
    uint32_t count; /* of characters in the buffer */
    uint32_t column;
    uint32_t since_check;
    uint8_t buffer[BUFFER_SIZE];
} printer;

/* Sets where characters go, and returns where they went. */
static uint32_t set_output(uint32_t where)
{
    uint32_t x = where;
    uint32_t y = 0;
    uint32_t carry;

    (void)Machine_OSByte(OSBYTE_SET_OUTPUT, &x, &y, &carry);
    return x;
}

static result_t check(void)
{
    uint32_t x = 1;
    uint32_t y = 0;
    uint32_t carry;

    return Machine_OSByte(OSBYTE_VERSION, &x, &y, &carry);
}

/* Acorn: 13FE4 */
void Printer_Initialise(void)
{
    printer_is_added = true;
    printer.is_open = false;
    printer.count = 0;
    printer.column = 0;
    printer.since_check = 0;
}

/* ---- Writing ---- */

/* Prints spaces up to the next tab stop. */
static void print_tab(void)
{
    do {
        Machine_WriteChar(' ');
        printer.column++;
        printer.since_check++;
    } while (!Device_IsTab(printer.column));
}

static void print(uint8_t c)
{
    if (!printer.is_raw && c == '\t') {
        print_tab();
        return;
    }
    Machine_WriteChar(c);
    printer.column = c == '\n' ? 0 : printer.column + 1;
    printer.since_check++;
}

/* Prints what is in the buffer.
   FAULT: this checks for Escape after 20 characters, but does nothing about it. A tab can also take
   the count past 20, and then it never checks again. Acorn: 1404B */
static void flush(void)
{
    (void)set_output(OUTPUT_TO_PRINTER_ONLY);
    for (uint32_t i = 0; i < printer.count; i++) {
        print(printer.buffer[i]);
        if (printer.since_check == COUNT_BETWEEN_CHECKS) {
            printer.since_check = 0;
            (void)check();
        }
    }
    printer.count = 0;
    (void)set_output(OUTPUT_WITHOUT_PRINTER);
}

static void put_in_buffer(uint8_t c)
{
    if (printer.count >= BUFFER_SIZE) {
        flush();
    }
    printer.buffer[printer.count] = c;
    printer.count++;
}

/* A new line needs a return too. Acorn: 1400F */
static void put(uint8_t c)
{
    if (c == '\n') {
        put_in_buffer('\r');
    }
    put_in_buffer(c);
}

/* A program is about to run, or has ended. Acorn: 13FF7, 14003 */
void Printer_ChangeEnvironment(void)
{
    if (printer_is_added) {
        flush();
    }
}

/* ---- Streams ---- */

/* Turns the printer on. Acorn: 140F2 */
static result_t start_printer(void)
{
    if (printer.is_open) {
        return Device_Error(IO_IN_USE);
    }
    const uint32_t old = set_output(OUTPUT_AS_USUAL);
    Machine_WriteChar(VDU_PRINTER_ON);
    const result_t result = check() < 0 ? Device_Error(IO_PRINTER_FAILED) : 0;
    (void)set_output(old);
    printer.is_open = result >= 0;
    return result;
}

/* Acorn: 14166 */
static void stop_printer(void)
{
    const uint32_t old = set_output(OUTPUT_AS_USUAL);

    Machine_WriteChar(VDU_PRINTER_OFF);
    (void)set_output(old);
    printer.is_open = false;
}

static void set_type(struct device_type *type, bool raw)
{
    type->flags = raw ? TYPE_OUTPUT : TYPE_LINES | TYPE_OUTPUT;
    type->columns = COLUMNS;
    type->rows = ROWS;
}

/* Acorn: 1422C */
result_t Printer_Stream(struct stream *stream, uint32_t function, uintptr_t argument)
{
    switch (function) {
    case STREAM_TYPE:
        set_type((struct device_type *)argument, (stream->status & STATUS_RAW) != 0);
        return 0;
    case STREAM_CLOSE:
        flush();
        stop_printer();
        return 0;
    case STREAM_WRITE:
        put((uint8_t)argument);
        if ((uint8_t)argument == '\n') {
            flush();
        }
        return 0;
    case STREAM_FLUSH:
        flush();
        return 0;
    case STREAM_BLOCK_WRITE:
        for (uint32_t i = 0; i < stream->parameter; i++) {
            put(((const uint8_t *)argument)[i]);
        }
        return 0;
    default:
        return Device_Error(IO_WRONG_OPERATION);
    }
}

/* ---- The driver ---- */

static bool is_raw_name(const char *name, uint32_t count)
{
    return String_EqualNoCaseCC(raw_name, sizeof raw_name - 1, name, count);
}

/* Acorn: 141A5 */
static result_t open_stream(const struct find *find, bool raw)
{
    struct stream *stream = AT(find->stream);

    if (find->mode != MODE_OUTPUT) {
        return Device_Error(IO_WRONG_MODE);
    }
    const result_t result = start_printer();
    if (result >= 0) {
        printer.is_raw = raw;
        stream->procedure = ADDRESS_OF(Printer_Stream);
        stream->mode = MODE_OUTPUT;
        stream->status = raw ? STATUS_RAW : 0;
    }
    return result;
}

/* Prints a file that is in memory. That can be the BBC Micro's memory. */
static result_t save(const struct driver_block *block, bool raw)
{
    const result_t result = start_printer();

    if (result < 0) {
        return result;
    }
    printer.is_raw = raw;
    if (block->length != 0) {
        const uint8_t *bytes = Machine_IOMemory(block->address, block->length);

        if (!bytes) {
            bytes = AT(block->address);
        }
        for (uint32_t i = 0; i < block->length; i++) {
            put(bytes[i]);
        }
        flush();
    }
    stop_printer();
    return 0;
}

/* Acorn: 13BFF */
result_t Printer_Driver(uint32_t function, const char *name, uint32_t name_count, const char *data,
                        uint32_t data_count, void *parameter)
{
    const bool raw = is_raw_name(name, name_count);
    uint32_t hash = 0;

    (void)data;
    (void)data_count;
    if (String_FindC(name, name_count, '#', &hash)) {
        return Error_WithText(FACILITY_FILE, PRINTER_NOT_FOUND, "", 1);
    }
    switch (function) {
    case DRIVER_ADDED:
        Printer_Initialise();
        return 0;
    case DRIVER_FIND:
        return open_stream(parameter, raw);
    case DRIVER_SAVE:
        return save(parameter, raw);
    case DRIVER_TYPE:
        set_type(parameter, raw);
        ((struct device_type *)parameter)->unknown = 15;
        return 0;
    case DRIVER_REMOVED:
    case DRIVER_LOG_ON:
    case DRIVER_LOG_OFF:
        return 0;
    default:
        return Device_Error(IO_WRONG_OPERATION);
    }
}
