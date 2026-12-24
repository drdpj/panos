/* A device for testing IO. It records what it is asked to do. io_original.py has the same.

   The device can't be added if its name begins with 'x'. The first character of the data says how
   a stream behaves:
     !   it can't be opened
     c   it gives an error when it is closed
     e   reading finds the end of the file
     f   reading and writing give an error */
#include "calls.h"

enum {
    TEST_ERROR = 99,
};

static void record_text(const char *text, uint32_t count)
{
    uint32_t length = String_LengthC(text, count);

    for (uint32_t i = 0; i < length; i++) {
        calls_write((uint8_t)text[i]);
    }
    calls_write('|');
}

static void record_word(uint32_t word)
{
    for (int i = 0; i < 4; i++) {
        calls_write((uint8_t)(word >> (8 * i)));
    }
}

/* Fills the ten words with different numbers. */
static void set_type(struct device_type *type, uint32_t first)
{
    type->flags = first;
    type->columns = first + 1;
    type->rows = first + 2;
    type->unknown = first + 3;
    for (uint32_t i = 0; i < sizeof type->rest / sizeof *type->rest; i++) {
        type->rest[i] = first + 4 + i;
    }
}

static result_t read_or_write_block(struct stream *stream, uint32_t function, char *buffer)
{
    if (function == STREAM_BLOCK_READ && stream->parameter != 0) {
        buffer[0] = 'Z';
    }
    stream->parameter /= 2;
    return stream->handle == 'f' ? PANOS_ERROR(FACILITY_IO, TEST_ERROR) : 0;
}

static result_t read(const struct stream *stream)
{
    if (stream->handle == 'e') {
        return PANOS_ERROR(FACILITY_IO, IO_END_OF_FILE);
    }
    return stream->handle == 'f' ? PANOS_ERROR(FACILITY_IO, TEST_ERROR) : 'A';
}

result_t calls_stream(struct stream *stream, uint32_t function, uintptr_t argument)
{
    calls_write('S');
    calls_write((uint8_t)function);
    record_word(stream->parameter);
    switch (function) {
    case STREAM_TYPE:
        set_type((struct device_type *)argument, 100);
        return 0;
    case STREAM_CLOSE:
        return stream->handle == 'c' ? PANOS_ERROR(FACILITY_IO, TEST_ERROR) : 0;
    case STREAM_READ:
    case STREAM_CURRENT:
        return read(stream);
    case STREAM_BLOCK_READ:
    case STREAM_BLOCK_WRITE:
        return read_or_write_block(stream, function, (char *)argument);
    default:
        record_word((uint32_t)argument);
        stream->parameter += function;
        return (result_t)function;
    }
}

static result_t open_stream(const struct find *find, const char *data)
{
    struct stream *stream = AT(find->stream);

    if (data[0] == '!') {
        return PANOS_ERROR(FACILITY_IO, TEST_ERROR);
    }
    stream->procedure = ADDRESS_OF(calls_stream);
    stream->mode = find->mode;
    stream->status = 0;
    stream->handle = (uint8_t)data[0];
    return 0;
}

result_t calls_driver(uint32_t function, const char *name, uint32_t name_count, const char *data,
                      uint32_t data_count, void *parameter)
{
    if (calls_has_tree()) {
        return calls_tree_driver(function, name, name_count, data, data_count, parameter);
    }
    calls_write('D');
    calls_write((uint8_t)function);
    record_text(name, name_count);
    record_text(data, data_count);
    switch (function) {
    case DRIVER_ADDED:
        return name[0] == 'x' ? PANOS_ERROR(FACILITY_IO, TEST_ERROR) : 0;
    case DRIVER_FIND:
        return open_stream(parameter, data);
    case DRIVER_TYPE:
        set_type(parameter, 200);
        return data[0] == '!' ? PANOS_ERROR(FACILITY_IO, TEST_ERROR) : 0;
    default:
        return PANOS_ERROR(FACILITY_IO, TEST_ERROR);
    }
}
