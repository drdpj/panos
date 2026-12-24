/* IO: reading and writing. From Panos 1.40, module 34 (0E2D4 to 0E4F2, and 0E5B3 to 0E609).
   Each procedure passes the work to the stream's own procedure. */
#include "device.h"

/* The same as IO_CallStream, for a stream that a program gave. Returns an error if it isn't
   open. */
static result_t call(stream_t stream, uint32_t function, uintptr_t argument)
{
    if (IO_Stream(stream)->magic != MAGIC_OPEN) {
        return Device_Error(IO_BAD_STREAM);
    }
    return IO_CallStream(stream, function, argument);
}

/* The same, for a function that also gives back a number. If the stream isn't open, *number stays
   as it was. */
static result_t call_for_number(stream_t stream, uint32_t function, uint32_t *number)
{
    if (IO_Stream(stream)->magic != MAGIC_OPEN) {
        return Device_Error(IO_BAD_STREAM);
    }
    result_t result = IO_CallStream(stream, function, 0);
    *number = IO_Stream(stream)->parameter;
    return result;
}

/* Reads or writes a block. The stream's parameter takes the length there, and brings back how much
   was done. */
static result_t transfer(stream_t stream, uint32_t function, uint32_t *done, uint32_t length,
                         uintptr_t buffer)
{
    IO_Stream(stream)->parameter = length;
    result_t result = IO_CallStream(stream, function, buffer);
    *done = IO_Stream(stream)->parameter;
    return result;
}

/* ---- The selected streams ---- */

/* Acorn: 0E2D4 */
result_t IO_WriteByte(uint32_t byte)
{
    return IO_CallStream(io_output, STREAM_WRITE, byte);
}

/* Acorn: 0E2E7 */
result_t IO_ReadByte(void)
{
    return IO_CallStream(io_input, STREAM_READ, 0);
}

/* Returns the next byte, and leaves it to be read again. Acorn: 0E2F9 */
result_t IO_CurrentByte(void)
{
    return IO_CallStream(io_input, STREAM_CURRENT, 0);
}

/* Acorn: 0E30B */
result_t IO_BlockRead(uint32_t *done, uint32_t length, void *buffer)
{
    return transfer(io_input, STREAM_BLOCK_READ, done, length, (uintptr_t)buffer);
}

/* Acorn: 0E32B */
result_t IO_BlockWrite(uint32_t *done, uint32_t length, const void *buffer)
{
    return transfer(io_output, STREAM_BLOCK_WRITE, done, length, (uintptr_t)buffer);
}

/* Acorn: 0E483 */
result_t IO_FlushOutput(void)
{
    return IO_CallStream(io_output, STREAM_FLUSH, 0);
}

/* ---- Any stream ---- */

/* Acorn: 0E34B */
result_t IO_SWriteByte(stream_t stream, uint32_t byte)
{
    return call(stream, STREAM_WRITE, byte);
}

/* Acorn: 0E36D */
result_t IO_SReadByte(stream_t stream)
{
    return call(stream, STREAM_READ, 0);
}

/* Acorn: 0E38E */
result_t IO_SCurrentByte(stream_t stream)
{
    return call(stream, STREAM_CURRENT, 0);
}

/* Acorn: 0E3AF */
result_t IO_SBlockRead(uint32_t *done, stream_t stream, uint32_t length, void *buffer)
{
    if (IO_Stream(stream)->magic != MAGIC_OPEN) {
        return Device_Error(IO_BAD_STREAM);
    }
    return transfer(stream, STREAM_BLOCK_READ, done, length, (uintptr_t)buffer);
}

/* Acorn: 0E3DD */
result_t IO_SBlockWrite(uint32_t *done, stream_t stream, uint32_t length, const void *buffer)
{
    if (IO_Stream(stream)->magic != MAGIC_OPEN) {
        return Device_Error(IO_BAD_STREAM);
    }
    return transfer(stream, STREAM_BLOCK_WRITE, done, length, (uintptr_t)buffer);
}

/* Acorn: 0E4D2 */
result_t IO_SFlushOutput(stream_t stream)
{
    return call(stream, STREAM_FLUSH, 0);
}

/* Acorn: 0E40B */
result_t IO_GetFileOffset(uint32_t *offset, stream_t stream)
{
    return call_for_number(stream, STREAM_GET_OFFSET, offset);
}

/* Acorn: 0E435 */
result_t IO_SetFileOffset(stream_t stream, uint32_t offset)
{
    return call(stream, STREAM_SET_OFFSET, offset);
}

/* Finds how many bytes can be read without waiting. Acorn: 0E459 */
result_t IO_BytesOutstanding(uint32_t *available, stream_t stream)
{
    return call_for_number(stream, STREAM_AVAILABLE, available);
}

/* Returns 1 at the end of the file, and 0 if there is more. It may have to read a byte to know, so
   at a keyboard it waits. Acorn: 0E495 */
result_t IO_EndOfFile(stream_t stream)
{
    if (IO_Stream(stream)->magic != MAGIC_OPEN) {
        return Device_Error(IO_BAD_STREAM);
    }
    if ((IO_Stream(stream)->status & STATUS_END) != 0) {
        return 1;
    }
    result_t result = IO_SCurrentByte(stream);
    if (result >= 0) {
        return 0;
    }
    return result == Device_Error(IO_END_OF_FILE) ? 1 : result;
}

/* ---- Finding out about streams ---- */

/* The stream's procedure sets as much as it knows. Acorn: 0E5B3 */
result_t IO_FullStreamType(struct device_type *type, stream_t stream)
{
    return call(stream, STREAM_TYPE, (uintptr_t)type);
}

/* Sets only the first three words. Acorn: 0E5D5 */
result_t IO_StreamType(struct device_type *type, stream_t stream)
{
    struct device_type full = {0};
    result_t result = IO_FullStreamType(&full, stream);

    if (result >= 0) {
        type->flags = full.flags;
        type->columns = full.columns;
        type->rows = full.rows;
    }
    return result;
}
