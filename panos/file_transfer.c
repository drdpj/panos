/* Reading and writing through a stream on a file. From Panos 1.40, module 31. */
#include "file_stream.h"

static uint8_t *next_byte(const struct stream *stream)
{
    return (uint8_t *)AT(stream->buffer.address) + stream->buffer.position;
}

static void copy(uint8_t *to, const uint8_t *from, uint32_t count)
{
    for (uint32_t i = 0; i < count; i++) {
        to[i] = from[i];
    }
}

/* ---- One byte ---- */

/* Acorn: part of 0C600 */
result_t FileStream_ReadByte(struct stream *stream, bool take)
{
    struct stream_buffer *buffer = &stream->buffer;

    if (stream->mode == MODE_OUTPUT) {
        return FileStream_WrongOperation();
    }
    if (buffer->position >= buffer->valid) {
        if (FileStream_IsWhole(stream)) {
            return FileStream_EndOfFile(stream);
        }
        result_t result = FileStream_Empty(stream, false);
        if (result >= 0) {
            result = FileStream_Fill(stream);
        }
        if (result < 0) {
            return result;
        }
    }
    uint8_t byte = *next_byte(stream);
    if (take) {
        buffer->position++;
    }
    return byte;
}

/* Acorn: part of 0C600 */
result_t FileStream_WriteByte(struct stream *stream, uint8_t byte)
{
    if (stream->mode == MODE_INPUT) {
        return FileStream_WrongOperation();
    }
    if (stream->buffer.position >= stream->buffer.size) {
        result_t result = FileStream_Empty(stream, true);

        if (result < 0) {
            return result;
        }
    }
    *next_byte(stream) = byte;
    stream->buffer.position++;
    return 0;
}

/* ---- Blocks ---- */

/* Reads more than the buffer can hold, straight to its place. Sets *done. */
static result_t read_directly(struct stream *stream, uint8_t *to, uint32_t length, uint32_t *done)
{
    struct stream_buffer *buffer = &stream->buffer;
    result_t result = Machine_ReadFile(stream->file, buffer->offset, length, to, done);

    if (result >= 0) {
        result = *done < length ? FileStream_EndOfFile(stream) : 0;
    }
    buffer->valid = 0;
    buffer->offset += *done;
    if (stream->mode == MODE_UPDATE) {
        (void)FileStream_Fill(stream);
    }
    return result;
}

/* Fills the buffer, and copies from it. If the file ends first, copies what there is and returns
   the error for that. Sets *done. */
static result_t read_through_buffer(struct stream *stream, uint8_t *to, uint32_t length,
                                    uint32_t *done)
{
    struct stream_buffer *buffer = &stream->buffer;
    result_t result = FileStream_Fill(stream);

    *done = 0;
    if (result < 0) {
        return result;
    }
    if (buffer->valid < length) {
        result = FileStream_EndOfFile(stream);
        length = buffer->valid;
    }
    copy(to, next_byte(stream), length);
    buffer->position += length;
    *done = length;
    return result;
}

/* The stream's parameter is the length, and then how much was read. Acorn: 0C427 */
result_t FileStream_ReadBlock(struct stream *stream, uint8_t *to)
{
    struct stream_buffer *buffer = &stream->buffer;
    uint32_t length = stream->parameter;
    uint32_t done;

    if (stream->mode == MODE_OUTPUT) {
        return FileStream_WrongOperation();
    }
    /* DIFFERENT: the position can be past what is valid: after writing at the end of the file, or
           after moving past the end of a file that is held whole. Then the original gets a negative
           number here, and copies memory until something stops it. */
    uint32_t held = buffer->valid > buffer->position ? buffer->valid - buffer->position : 0;
    if (held > length) {
        held = length;
    }
    copy(to, next_byte(stream), held);
    buffer->position += held;
    stream->parameter = held;
    length -= held;
    if (length == 0) {
        return 0;
    }
    if (FileStream_IsWhole(stream)) {
        return FileStream_EndOfFile(stream);
    }
    result_t result = FileStream_Empty(stream, false);
    if (result < 0) {
        return result;
    }
    if (length < buffer->size) {
        result = read_through_buffer(stream, to + held, length, &done);
    } else {
        result = read_directly(stream, to + held, length, &done);
    }
    stream->parameter = held + done;
    return result;
}

/* Acorn: 0C562 */
result_t FileStream_WriteBlock(struct stream *stream, const uint8_t *from)
{
    struct stream_buffer *buffer = &stream->buffer;
    uint32_t length = stream->parameter;

    if (stream->mode == MODE_INPUT) {
        return FileStream_WrongOperation();
    }
    if (length == 0) {
        return 0;
    }
    if (buffer->position + length < buffer->size) {
        copy(next_byte(stream), from, length);
        buffer->position += length;
        return 0;
    }

    uint32_t offset = buffer->offset + buffer->position;
    result_t result = FileStream_Empty(stream, false);
    if (result < 0) {
        return result;
    }
    result = Machine_WriteFile(stream->file, offset, length, from);
    buffer->offset = offset + length;
    if (stream->mode == MODE_UPDATE) {
        (void)FileStream_Fill(stream);
    }
    return result;
}
