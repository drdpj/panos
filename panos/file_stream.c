/* Streams on files. From Panos 1.40, modules 31 (0C2D8 to 0C7E9), 24 (09AF3 to 09C10) and 23 (073AF
   to 073FE).

   A stream has a buffer that holds a part of the file:

     offset      where that part is in the file
     position    where the next byte is, from the start of the buffer
     valid       how many bytes were read from the file

   Bytes that are written stay in the buffer until it is full, or the stream moves, is flushed or is
   closed. A file of up to 2 KB that is only read is held whole, and is then closed at once.

   DIFFERENT: the original called the BBC Micro's filing systems. The calls in machine.h take their
   place.

   The buffer itself is in file_buffer.c, and file_transfer.c reads and writes. */
#include "file_stream.h"

enum {
    BUFFER_SIZE = 512,
    LARGEST_WHOLE = 2048,
};

/* ---- Offsets ---- */

/* Moves to a place in the file.
   FAULT: for a stream that reads and writes, moving to the end of the file gives the error for the
   end, though it has moved, unless the end is in the buffer. Acorn: part of 0C600 */
static result_t set_offset(struct stream *stream, uint32_t offset)
{
    struct stream_buffer *buffer = &stream->buffer;

    stream->status &= ~(uint32_t)STATUS_END;
    if (stream->mode != MODE_INPUT && buffer->valid < buffer->position) {
        buffer->valid = buffer->position;
    }
    if (offset >= buffer->offset && offset <= buffer->offset + buffer->valid) {
        buffer->position = offset - buffer->offset;
        return 0;
    }
    if (FileStream_IsWhole(stream)) {
        buffer->position = offset;
        return 0;
    }
    result_t result = FileStream_Empty(stream, false);
    if (result < 0) {
        return result;
    }
    buffer->offset = offset;
    return stream->mode == MODE_UPDATE ? FileStream_Fill(stream) : result;
}

/* Puts in the stream's parameter how many bytes there are before the end. Acorn: part of 0C600 */
static result_t count_available(struct stream *stream)
{
    const struct stream_buffer *buffer = &stream->buffer;
    uint32_t offset = buffer->offset + buffer->position;
    uint32_t length = 0;

    if (stream->mode == MODE_OUTPUT) {
        return FileStream_WrongOperation();
    }
    if (FileStream_IsWhole(stream)) {
        stream->parameter = buffer->valid - buffer->position;
        return 0;
    }
    result_t result = Machine_FileLength(stream->file, &length);
    if (result < 0) {
        return result;
    }
    stream->parameter = length > offset ? length - offset : 0;
    return 0;
}

/* ---- The stream ---- */

/* Acorn: 0C3C2 */
static void describe(const struct stream *stream, struct device_type *type)
{
    static const uint32_t flags[] = {
        [MODE_INPUT] = TYPE_FILE | TYPE_INPUT,
        [MODE_OUTPUT] = TYPE_FILE | TYPE_OUTPUT,
        [MODE_UPDATE] = TYPE_FILE | TYPE_UPDATE,
    };

    if (stream->mode <= MODE_UPDATE) {
        type->flags = flags[stream->mode];
    }
    type->columns = 0;
    type->rows = 0;
}

/* Writes what is left, and closes the file. If both fail, returns the first error. Acorn: 0C3F8 */
static result_t close(struct stream *stream)
{
    result_t written = FileStream_Empty(stream, false);
    result_t closed = 0;

    Storage_Deallocate(&stream->buffer.address);
    if (!FileStream_IsWhole(stream)) {
        closed = Machine_CloseFile(stream->file);
    }
    return written < 0 ? written : closed;
}

static result_t flush(struct stream *stream)
{
    result_t result = FileStream_Empty(stream, true);

    return result < 0 ? result : Machine_FlushFile(stream->file);
}

/* The name is ours. Acorn: 0C600 */
result_t File_Stream(struct stream *stream, uint32_t function, uintptr_t argument)
{
    switch (function) {
    case STREAM_TYPE:
        describe(stream, (struct device_type *)argument);
        return 0;
    case STREAM_CLOSE:
        return close(stream);
    case STREAM_READ:
    case STREAM_CURRENT:
        return FileStream_ReadByte(stream, function == STREAM_READ);
    case STREAM_WRITE:
        return FileStream_WriteByte(stream, (uint8_t)argument);
    case STREAM_FLUSH:
        return flush(stream);
    case STREAM_BLOCK_READ:
        return FileStream_ReadBlock(stream, (uint8_t *)argument);
    case STREAM_BLOCK_WRITE:
        return FileStream_WriteBlock(stream, (const uint8_t *)argument);
    case STREAM_GET_OFFSET:
        stream->parameter = stream->buffer.offset + stream->buffer.position;
        return 0;
    case STREAM_SET_OFFSET:
        return set_offset(stream, (uint32_t)argument);
    case STREAM_AVAILABLE:
        return count_available(stream);
    default:
        return FileStream_WrongOperation();
    }
}

/* ---- Opening ---- */

/* Reads a small file into the buffer. */
static result_t read_whole(struct stream *stream, uint32_t length)
{
    uint32_t done;
    result_t result = Machine_ReadFile(stream->file, 0, length, AT(stream->buffer.address), &done);

    if (result < 0) {
        Storage_Deallocate(&stream->buffer.address);
    }
    stream->buffer.valid = length;
    stream->status |= STATUS_WHOLE;
    return result;
}

/* Makes the buffer, and reads the file if it is small. */
static result_t prepare(struct stream *stream)
{
    uint32_t length = 0;
    result_t result = Machine_FileLength(stream->file, &length);

    if (result < 0) {
        return result;
    }
    if (stream->mode == MODE_INPUT && length <= LARGEST_WHOLE &&
        FileStream_NewBuffer(&stream->buffer, length)) {
        return read_whole(stream, length);
    }
    return FileStream_NewBuffer(&stream->buffer, BUFFER_SIZE) ? 0 : Device_Error(IO_NO_ROOM);
}

/* Makes a stream for a file that the driver has opened, whose number is "file". If it fails, closes
   the file. The name is ours. Acorn: the end of 09AF3 */
result_t File_OpenStream(struct stream *stream, uint32_t mode, uint32_t file)
{
    static const char message[] = "IO - Failed to close file";

    stream->procedure = ADDRESS_OF(File_Stream);
    stream->mode = mode;
    stream->status = 0;
    stream->file = file;
    stream->file_unused = NIL;
    result_t result = prepare(stream);
    if ((result < 0 || FileStream_IsWhole(stream)) && Machine_CloseFile(file) < 0) {
        Debug_Panic(message, sizeof message - 1);
    }
    return result;
}
