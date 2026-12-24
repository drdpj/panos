/* The buffer of a stream on a file. From Panos 1.40, modules 23 and 31. file_stream.c explains it.
 */
#include "file_stream.h"

result_t FileStream_WrongOperation(void)
{
    return Device_Error(IO_WRONG_OPERATION);
}

/* The end of the file has been found. */
result_t FileStream_EndOfFile(struct stream *stream)
{
    stream->status |= STATUS_END;
    return Device_Error(IO_END_OF_FILE);
}

bool FileStream_IsWhole(const struct stream *stream)
{
    return (stream->status & STATUS_WHOLE) != 0;
}

/* Returns false if there is no room for it. Acorn: 073AF */
bool FileStream_NewBuffer(struct stream_buffer *buffer, uint32_t size)
{
    Storage_Allocate(&buffer->address, size);
    buffer->size = buffer->address != NIL ? size : 0;
    buffer->position = 0;
    buffer->valid = 0;
    buffer->offset = 0;
    return buffer->address != NIL;
}

/* Fills the buffer from the file. Fails if there is nothing more there. Acorn: 0C2D8 */
result_t FileStream_Fill(struct stream *stream)
{
    struct stream_buffer *buffer = &stream->buffer;
    uint32_t done = 0;
    result_t result = Machine_ReadFile(stream->file, buffer->offset + buffer->position,
                                       buffer->size, AT(buffer->address), &done);

    buffer->valid = done;
    buffer->position = 0;
    if (result >= 0 && done == 0) {
        return FileStream_EndOfFile(stream);
    }
    return result < 0 ? result : 0;
}

/* Empties the buffer, and writes what is in it if the stream can write. If "refill" is true, a
   stream for both reading and writing then fills it again.
   FAULT: such a stream writes back all that it read, and goes on from the end of that. So after one
   byte is read, IO_SFlushOutput moves up to 511 bytes on. Acorn: 0C346 */
result_t FileStream_Empty(struct stream *stream, bool refill)
{
    struct stream_buffer *buffer = &stream->buffer;
    result_t result = 0;

    if (stream->mode == MODE_INPUT) {
        if (!FileStream_IsWhole(stream)) {
            buffer->offset += buffer->position;
            buffer->position = 0;
            buffer->valid = 0;
        }
        return 0;
    }
    if (buffer->position < buffer->valid) {
        buffer->position = buffer->valid;
    }
    if (buffer->position != 0) {
        result =
            Machine_WriteFile(stream->file, buffer->offset, buffer->position, AT(buffer->address));
        buffer->offset += buffer->position;
    }
    buffer->position = 0;
    buffer->valid = 0;
    if (stream->mode == MODE_UPDATE && refill) {
        (void)FileStream_Fill(stream);
    }
    return result;
}
