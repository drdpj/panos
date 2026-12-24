/* The device "store:": the streams of its files. From Panos 1.40, module 48 (161F6). They have no
   buffer, as the files are in store already. */
#include "machine.h"
#include "store_device_private.h"

/* These are the flags that IO gives for a stream. */
enum {
    FLAGS_INPUT = 37,
    FLAGS_OUTPUT = 41,
    FLAGS_UPDATE = 49,
};

static struct open_store_file *open_file(const struct stream *stream)
{
    return StoreDevice_OpenFile(stream->file);
}

static uint8_t *byte_at(address_t extent, result_t offset)
{
    return (uint8_t *)AT(((const struct extent *)AT(extent))->data) + offset;
}

/* ---- One byte ---- */

static result_t read_byte(struct stream *stream, bool take)
{
    struct open_store_file *open = open_file(stream);
    address_t extent;
    result_t offset = StoreDevice_FindOffset(open->file, open->offset, &extent, false);

    if (open->offset >= open->length) {
        stream->status |= STATUS_END;
        return Device_Error(IO_END_OF_FILE);
    }
    open->offset += take ? 1 : 0;
    return *byte_at(extent, offset);
}

/* A file is as long as the last byte that was written makes it. */
static void move_on(struct open_store_file *open, uint32_t count)
{
    open->offset += count;
    if (open->length < open->offset) {
        open->length = open->offset;
    }
}

static result_t write_byte(struct stream *stream, uint8_t byte)
{
    struct open_store_file *open = open_file(stream);
    address_t extent;
    result_t offset = StoreDevice_FindOffset(open->file, open->offset, &extent, true);

    if (offset < 0) {
        return offset;
    }
    *byte_at(extent, offset) = byte;
    move_on(open, 1);
    return 0;
}

/* ---- Blocks ---- */

static void copy(uint8_t *to, const uint8_t *from, uint32_t count)
{
    for (uint32_t i = 0; i < count; i++) {
        to[i] = from[i];
    }
}

/* How many bytes of an extent there are from an offset, or "most" if that is less. */
static uint32_t bytes_left(address_t extent, result_t offset, uint32_t most)
{
    uint32_t left = ((const struct extent *)AT(extent))->high - (uint32_t)offset + 1;

    return left < most ? left : most;
}

/* Reads as many bytes as the stream's parameter says, and sets it to how many there were. If they
   reach the end of the file, that is an error, even if there were enough.

   DIFFERENT: if the file has more store than it uses, as one that is being written has, the
   original never comes back from reading past its end. Acorn: 16337 */
static result_t read_block(struct stream *stream, uint8_t *to)
{
    struct open_store_file *open = open_file(stream);
    uint32_t wanted = stream->parameter;
    uint32_t left = open->offset < open->length ? open->length - open->offset : 0;
    bool reaches_end = wanted >= left;
    uint32_t done = 0;

    wanted = reaches_end ? left : wanted;
    while (done < wanted) {
        address_t extent;
        result_t offset = StoreDevice_FindOffset(open->file, open->offset, &extent, false);
        uint32_t count = bytes_left(extent, offset, wanted - done);

        copy(to + done, byte_at(extent, offset), count);
        done += count;
        open->offset += count;
    }
    stream->parameter = done;
    if (reaches_end) {
        stream->status |= STATUS_END;
        return Device_Error(IO_END_OF_FILE);
    }
    return 0;
}

/* Writes as many bytes as the stream's parameter says, and sets it to how many were written, which
   is less if the store is full. Acorn: 16424 */
static result_t write_block(struct stream *stream, const uint8_t *from)
{
    struct open_store_file *open = open_file(stream);
    uint32_t wanted = stream->parameter;
    uint32_t done = 0;

    do {
        address_t extent;
        result_t offset = StoreDevice_FindOffset(open->file, open->offset, &extent, true);

        if (offset < 0) {
            stream->parameter = done;
            return offset;
        }
        uint32_t count = bytes_left(extent, offset, wanted - done);
        copy(byte_at(extent, offset), from + done, count);
        done += count;
        move_on(open, count);
    } while (done < wanted);
    stream->parameter = done;
    return 0;
}

/* ---- The stream ---- */

static void describe(const struct stream *stream, struct device_type *type)
{
    static const uint32_t flags[] = {
        [MODE_INPUT] = FLAGS_INPUT,
        [MODE_OUTPUT] = FLAGS_OUTPUT,
        [MODE_UPDATE] = FLAGS_UPDATE,
    };

    type->flags = flags[stream->mode];
    type->columns = 0;
    type->rows = 0;
}

static bool is_allowed(const struct stream *stream, uint32_t function)
{
    switch (function) {
    case STREAM_READ:
    case STREAM_CURRENT:
    case STREAM_BLOCK_READ:
    case STREAM_AVAILABLE:
        return stream->mode != MODE_OUTPUT;
    case STREAM_WRITE:
    case STREAM_BLOCK_WRITE:
        return stream->mode != MODE_INPUT;
    default:
        return function <= STREAM_AVAILABLE;
    }
}

/* FAULT: a stream can be moved past the end of its file. What is written then comes after bytes
   that may be anything, and STREAM_AVAILABLE gives a very large number. Acorn: 161F6 */
result_t StoreDevice_Stream(struct stream *stream, uint32_t function, uintptr_t argument)
{
    struct open_store_file *open = open_file(stream);

    if (!is_allowed(stream, function)) {
        return Device_Error(IO_WRONG_OPERATION);
    }
    switch (function) {
    case STREAM_TYPE:
        describe(stream, (struct device_type *)argument);
        return 0;
    case STREAM_CLOSE:
        StoreDevice_Close(open);
        return 0;
    case STREAM_READ:
    case STREAM_CURRENT:
        return read_byte(stream, function == STREAM_READ);
    case STREAM_WRITE:
        return write_byte(stream, (uint8_t)argument);
    case STREAM_BLOCK_READ:
        return read_block(stream, (uint8_t *)argument);
    case STREAM_BLOCK_WRITE:
        return write_block(stream, (const uint8_t *)argument);
    case STREAM_GET_OFFSET:
        stream->parameter = open->offset;
        return 0;
    case STREAM_SET_OFFSET:
        stream->status &= ~(uint32_t)STATUS_END;
        open->offset = (uint32_t)argument;
        return 0;
    case STREAM_AVAILABLE:
        stream->parameter = open->length - open->offset;
        return 0;
    default: /* STREAM_FLUSH, as there is nothing to do for it */
        return 0;
    }
}
