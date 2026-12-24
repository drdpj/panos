/* Console: streams for the screen and keyboard. From Panos 1.40, module 47 (14DAD to 14F89).
   console.c has the procedures that read and write a character. */
#include "device.h"

enum {
    OSBYTE_COUNT_BUFFER = 128,
    OSBYTE_READ_VDU_VARIABLES = 160,
    KEYBOARD_BUFFER = 255,
    VDU_BOTTOM_ROW = 9, /* the bottom of the text window. The next variable is its right */
};

/* ---- For streams that can't be read or written ---- */

/* Acorn: 14DAD */
result_t Console_RefuseRead(bool take)
{
    (void)take;
    return Device_Error(IO_WRONG_OPERATION);
}

/* Acorn: 14DC5 */
result_t Console_RefuseWrite(uint8_t c)
{
    (void)c;
    return Device_Error(IO_WRONG_OPERATION);
}

/* Acorn: 14DB8 */
result_t Console_ReadEnd(bool take)
{
    (void)take;
    return Device_Error(IO_END_OF_FILE);
}

/* ---- Streams ---- */

static result_t read(const struct stream *stream, bool take)
{
    return PROCEDURE_AT(reader_t, stream->reader)(take);
}

/* Reads a byte. After an error, or the end of the file, the stream can't be read again. The one
   exception is the end of the file found by CurrentByte, which can be found again. */
static result_t read_byte(struct stream *stream, bool take)
{
    result_t result = read(stream, take);

    if (result >= 0) {
        return result;
    }
    stream->reader = ADDRESS_OF(Console_RefuseRead);
    if (result == Device_Error(IO_END_OF_FILE)) {
        stream->status |= STATUS_END;
        if (!take) {
            stream->reader = ADDRESS_OF(Console_ReadEnd);
        }
    }
    return result;
}

/* Reads as many bytes as the stream's parameter says, or to the end of a line. Sets the parameter
   to the number read. Returns the last byte, or an error. */
static result_t read_block(struct stream *stream, uint8_t *buffer)
{
    uint8_t line_end = (stream->status & STATUS_RAW) != 0 ? '\r' : '\n';
    uint32_t count = 0;
    result_t result = 0;

    while (count < stream->parameter) {
        result = read(stream, true);
        if (result < 0) {
            break;
        }
        buffer[count] = (uint8_t)result;
        count++;
        if ((uint8_t)result == line_end) {
            break;
        }
    }
    stream->parameter = count;
    return result;
}

/* Writes as many bytes as the stream's parameter says. Sets the parameter to the number written.
   Stops if an event is waiting. */
static result_t write_block(struct stream *stream, const uint8_t *buffer)
{
    writer_t write = PROCEDURE_AT(writer_t, stream->writer);
    uint32_t count = 0;
    result_t result = 0;

    while (count < stream->parameter) {
        result = handler_event_waiting != 0 ? handler_event_error : write(buffer[count]);
        if (result < 0) {
            break;
        }
        count++;
    }
    stream->parameter = count;
    return result;
}

/* Sets the stream's parameter to the number of characters that can be read without waiting. */
static result_t count_available(struct stream *stream)
{
    uint32_t x = KEYBOARD_BUFFER;
    uint32_t y = 0;
    uint32_t carry;

    if (stream->mode == MODE_OUTPUT) {
        return Device_Error(IO_WRONG_OPERATION);
    }
    if ((stream->status & STATUS_RAW) == 0) {
        stream->parameter = Console_LineLeft();
        return 0;
    }
    result_t result = Machine_OSByte(OSBYTE_COUNT_BUFFER, &x, &y, &carry);
    stream->parameter = x;
    return result;
}

/* FAULT: the size of the screen comes out one too small, unlike that of the device, as the last
   column and row are counted from 0. If OS_BYTE fails, it isn't set. */
static result_t describe_stream(const struct stream *stream, struct device_type *type)
{
    static const uint32_t flags[] = {
        [MODE_INPUT] = TYPE_KEYBOARD | TYPE_INPUT,
        [MODE_OUTPUT] = TYPE_OUTPUT,
        [MODE_UPDATE] = TYPE_KEYBOARD | TYPE_INPUT | TYPE_OUTPUT | TYPE_UPDATE,
    };
    uint32_t x = VDU_BOTTOM_ROW;
    uint32_t y = 0;
    uint32_t carry;

    if (stream->mode <= MODE_UPDATE) {
        type->flags = flags[stream->mode];
    }
    if ((stream->status & STATUS_RAW) == 0) {
        type->flags |= TYPE_LINES;
    }
    result_t result = Machine_OSByte(OSBYTE_READ_VDU_VARIABLES, &x, &y, &carry);
    if (result >= 0) {
        type->columns = y;
        type->rows = x;
    }
    return result;
}

/* Acorn: 14DD0 */
result_t Console_Stream(struct stream *stream, uint32_t function, uintptr_t argument)
{
    switch (function) {
    case STREAM_TYPE:
        return describe_stream(stream, (struct device_type *)argument);
    case STREAM_CLOSE:
    case STREAM_FLUSH:
        return 0;
    case STREAM_READ:
        return read_byte(stream, true);
    case STREAM_CURRENT:
        return read_byte(stream, false);
    case STREAM_WRITE:
        return PROCEDURE_AT(writer_t, stream->writer)((uint8_t)argument);
    case STREAM_BLOCK_READ:
        return read_block(stream, (uint8_t *)argument);
    case STREAM_BLOCK_WRITE:
        return write_block(stream, (const uint8_t *)argument);
    case STREAM_AVAILABLE:
        return count_available(stream);
    default:
        return Device_Error(IO_WRONG_OPERATION);
    }
}
