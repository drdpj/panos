/* The device "rs423:", which is the BBC Micro's serial port. From Panos 1.40, module 44 (142DC to
   1455F). */
#include "port_devices.h"

enum {
    OSBYTE_SET_INPUT = 2,
    INPUT_FROM_KEYBOARD = 0,
    INPUT_FROM_BOTH = 2, /* the keyboard is read, and the port fills its buffer */
    OSBYTE_SET_OUTPUT = 3,
    OUTPUT_TO_PORT_ONLY = 7,
    OSBYTE_FLUSH_BUFFER = 21,
    OSBYTE_COUNT_BUFFER = 128,
    OSBYTE_READ_BUFFER = 145,
    PORT_BUFFER = 1,
    COUNT_PORT_BUFFER = 254,
    FILE_BAD_DEVICE = 8,
};

static uint32_t readers; /* how many streams that can read are open */

static uint32_t os_byte(uint32_t a, uint32_t x)
{
    uint32_t y = 0;
    uint32_t carry;

    (void)Machine_OSByte(a, &x, &y, &carry);
    return x;
}

/* Acorn: 14552 */
void Serial_Initialise(void)
{
    readers = 0;
}

/* ---- Streams ---- */

static bool can_read(uint32_t mode)
{
    return mode == MODE_INPUT || mode == MODE_UPDATE;
}

/* Waits for a character. */
static uint8_t read(void)
{
    uint32_t x;
    uint32_t y;
    uint32_t carry;

    do {
        x = PORT_BUFFER;
        y = 0;
        (void)Machine_OSByte(OSBYTE_READ_BUFFER, &x, &y, &carry);
    } while (carry != 0);
    return (uint8_t)y;
}

static void read_block(struct stream *stream, uint8_t *to)
{
    for (uint32_t i = 0; i < stream->parameter; i++) {
        to[i] = read();
    }
}

/* DIFFERENT: for more than one character, the original writes to the Tube itself. */
static void write(const uint8_t *from, uint32_t length)
{
    const uint32_t old = os_byte(OSBYTE_SET_OUTPUT, OUTPUT_TO_PORT_ONLY);

    for (uint32_t i = 0; i < length; i++) {
        Machine_WriteChar(from[i]);
    }
    (void)os_byte(OSBYTE_SET_OUTPUT, old);
}

static void describe(const struct stream *stream, struct device_type *type)
{
    static const uint32_t flags[] = {
        [MODE_INPUT] = TYPE_INPUT,
        [MODE_OUTPUT] = TYPE_OUTPUT,
        [MODE_UPDATE] = TYPE_UPDATE,
    };

    if (stream->mode <= MODE_UPDATE) {
        type->flags = flags[stream->mode];
    }
    if ((stream->status & STATUS_RAW) == 0) {
        type->flags |= TYPE_LINES;
    }
    type->columns = 0;
    type->rows = 0;
}

static void close(const struct stream *stream)
{
    if (!can_read(stream->mode)) {
        return;
    }
    if (readers <= 1) {
        readers = 1;
        (void)os_byte(OSBYTE_SET_INPUT, INPUT_FROM_KEYBOARD);
    }
    readers--;
}

/* Acorn: 1439D */
result_t Serial_Stream(struct stream *stream, uint32_t function, uintptr_t argument)
{
    const uint8_t c = (uint8_t)argument;

    switch (function) {
    case STREAM_TYPE:
        describe(stream, (struct device_type *)argument);
        return 0;
    case STREAM_CLOSE:
        close(stream);
        return 0;
    case STREAM_READ:
        return read();
    case STREAM_WRITE:
        write(&c, 1);
        return 0;
    case STREAM_FLUSH:
        return 0;
    case STREAM_BLOCK_READ:
        read_block(stream, (uint8_t *)argument);
        return 0;
    case STREAM_BLOCK_WRITE:
        write((const uint8_t *)argument, stream->parameter);
        return 0;
    case STREAM_AVAILABLE:
        if (stream->mode == MODE_OUTPUT) {
            return Device_Error(IO_WRONG_OPERATION);
        }
        stream->parameter = os_byte(OSBYTE_COUNT_BUFFER, COUNT_PORT_BUFFER);
        return 0;
    default:
        return Device_Error(IO_WRONG_OPERATION);
    }
}

/* ---- The driver ---- */

static void open_stream(const struct find *find)
{
    struct stream *stream = AT(find->stream);

    stream->procedure = ADDRESS_OF(Serial_Stream);
    stream->mode = find->mode;
    stream->status = STATUS_RAW;
    if (can_read(find->mode)) {
        if (readers == 0) {
            (void)os_byte(OSBYTE_FLUSH_BUFFER, PORT_BUFFER);
            (void)os_byte(OSBYTE_SET_INPUT, INPUT_FROM_BOTH);
        }
        readers++;
    }
}

/* Acorn: 142DC */
result_t Serial_Driver(uint32_t function, const char *name, uint32_t name_count, const char *data,
                       uint32_t data_count, void *parameter)
{
    struct device_type *type = parameter;
    uint32_t hash = 0;

    (void)data;
    (void)data_count;
    if (String_FindC(name, name_count, '#', &hash)) {
        return Error_WithText(FACILITY_FILE, FILE_BAD_DEVICE, name, name_count);
    }
    switch (function) {
    case DRIVER_FIND:
        open_stream(parameter);
        return 0;
    case DRIVER_TYPE:
        type->flags = TYPE_INPUT | TYPE_OUTPUT;
        type->columns = 0;
        type->rows = 0;
        type->unknown = 15;
        return 0;
    case DRIVER_ADDED:
    case DRIVER_REMOVED:
    case DRIVER_LOG_ON:
    case DRIVER_LOG_OFF:
        return 0;
    default:
        return Device_Error(IO_WRONG_OPERATION);
    }
}

/* ---- Both devices ---- */

/* Acorn: 074A1 */
void Ports_Add(void)
{
    static const struct {
        const char *name;
        driver_t driver;
    } devices[] = {
        {"lp", Printer_Driver},
        {"rawlp", Printer_Driver},
        {"printer", Printer_Driver},
        {"rs423", Serial_Driver},
    };

    for (uint32_t i = 0; i < sizeof devices / sizeof *devices; i++) {
        (void)IO_AddDevice(devices[i].name, String_LengthS(devices[i].name), devices[i].driver);
    }
}

void Ports_Start(void)
{
    Printer_Initialise();
    Serial_Initialise();
    Ports_Add();
}
