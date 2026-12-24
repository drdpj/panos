/* IO: opening, closing and selecting streams. From Panos 1.40, module 34 (0DBE4 to 0E643).

     io.c               this file
     io_transfer.c      reading and writing
     io_devices.c       the list of devices
     io_environment.c   environments, and the records of streams
     io_signal.c        the X versions, which signal errors
     device.c           what the drivers share, and starting them
     device_name.c      taking names apart, and aliases
     console_device.c   the driver for the screen and keyboard
     console_stream.c   its streams
     null_device.c      the driver for "null:" */
#include "device.h"

/* ---- Opening ---- */

/* A stream open for both can be used in either mode. */
static bool allows_mode(stream_t stream, uint32_t mode)
{
    uint32_t open_mode = IO_Stream(stream)->mode;

    return open_mode == mode || open_mode == MODE_UPDATE;
}

/* Gives a stream its name, such as "adfs:report". The name is lost if there is no room. */
static void name_stream(struct stream *stream, const struct parts *parts)
{
    char name[DEVICE_PART_COUNT + DATA_PART_COUNT + 1];

    String_ConcatCC(parts->name, parts->name_count, ":", 2, name, sizeof name);
    String_ConcatCC(name, sizeof name, parts->data, parts->data_count, name, sizeof name);

    const char *copy = String_CopyCS(name, sizeof name);
    stream->name = copy ? ADDRESS_OF(copy) : NIL;
    stream->name_length = String_LengthC(name, sizeof name);
}

/* Opens a stream on a device, and returns it.
   FAULT: if there is no room for more streams, IO_NewStream returns the null stream, but this looks
   for NIL. So the driver opens the null stream itself, and the program gets it. From then on, using
   a stream that was never selected doesn't give an error, but uses that device. */
static result_t open_stream(const struct parts *parts, uint32_t mode)
{
    stream_t stream = IO_NewStream();

    if (stream == NIL) {
        return Device_Error(IO_NO_STREAMS);
    }
    IO_Stream(stream)->device = parts->device;
    name_stream(IO_Stream(stream), parts);

    struct find find = {mode, stream};
    const struct device *device = AT(parts->device);
    result_t result = PROCEDURE_AT(driver_t, device->driver)(
        DRIVER_FIND, parts->name, parts->name_count, parts->data, parts->data_count, &find);
    if (result < 0) {
        (void)IO_ReleaseStream(stream);
        return result;
    }
    return (result_t)stream;
}

/* Opens a stream by name. A special name gives the stream that is remembered, which must be open in
   the right mode. Acorn: 0E089 */
static result_t find_stream(const char *name, uint32_t count, uint32_t mode)
{
    char device_part[DEVICE_PART_COUNT + 1];
    char data_part[DATA_PART_COUNT + 1];
    struct parts parts = {
        NIL, device_part, DEVICE_PART_COUNT, data_part, DATA_PART_COUNT, 0,
    };
    result_t result = Device_Split(name, count, &parts, true, true, true);

    if (result < 0) {
        return result;
    }
    if (parts.flag != 0) {
        return allows_mode((stream_t)result, mode) ? result : Device_Error(IO_WRONG_OPERATION);
    }
    return open_stream(&parts, mode);
}

/* Acorn: 0E188 */
result_t IO_FindInput(const char *name, uint32_t count)
{
    return find_stream(name, count, MODE_INPUT);
}

/* Acorn: 0E199 */
result_t IO_FindOutput(const char *name, uint32_t count)
{
    return find_stream(name, count, MODE_OUTPUT);
}

/* Acorn: 0E1AA */
result_t IO_FindUpdate(const char *name, uint32_t count)
{
    return find_stream(name, count, MODE_UPDATE);
}

/* ---- Closing ---- */

/* Closes a stream. One that belongs to another environment stays open, but that isn't an error.
   FAULT: if it was the control or error stream, that is still remembered. Acorn: 0E1BB */
result_t IO_CloseStream(stream_t stream)
{
    if (IO_Stream(stream)->magic != MAGIC_OPEN) {
        return Device_Error(IO_BAD_STREAM);
    }
    if (!IO_IsInEnvironment(stream)) {
        return 0;
    }
    if (io_input == stream) {
        io_input = io_null_stream;
    }
    if (io_output == stream) {
        io_output = io_null_stream;
    }
    return IO_ReleaseStream(stream);
}

/* ---- Selecting ---- */

/* Remembers a stream. If it can't be used in this mode, remembers the null stream instead.
   Acorn: 0E1F6 */
static result_t remember(uint32_t mode, stream_t stream, stream_t *remembered)
{
    if (IO_Stream(stream)->magic != MAGIC_OPEN) {
        *remembered = io_null_stream;
        return Device_Error(IO_BAD_STREAM);
    }
    if (mode != MODE_ANY && !allows_mode(stream, mode)) {
        *remembered = io_null_stream;
        return Device_Error(IO_WRONG_OPERATION);
    }
    *remembered = stream;
    return 0;
}

/* Acorn: 0E233 */
result_t IO_SelectInput(stream_t stream)
{
    return remember(MODE_INPUT, stream, &io_input);
}

/* Acorn: 0E244 */
result_t IO_SelectOutput(stream_t stream)
{
    return remember(MODE_OUTPUT, stream, &io_output);
}

/* Selects a stream for both. Acorn: 0E255 */
result_t IO_SelectUpdate(stream_t stream)
{
    result_t result = remember(MODE_UPDATE, stream, &io_input);

    io_output = io_input;
    return result;
}

/* Acorn: 0E26C */
result_t IO_SetControlStream(stream_t stream)
{
    return remember(MODE_ANY, stream, &io_control);
}

/* Acorn: 0E27D */
result_t IO_SetErrorStream(stream_t stream)
{
    return remember(MODE_ANY, stream, &io_error);
}

/* Returns a stream, or an error if it is the null one. Acorn: 0E28E */
static result_t unless_null(stream_t stream)
{
    return stream == io_null_stream ? Device_Error(IO_NONE_SELECTED) : (result_t)stream;
}

/* Acorn: 0E2A4 */
result_t IO_InputStream(void)
{
    return unless_null(io_input);
}

/* Acorn: 0E2B0 */
result_t IO_OutputStream(void)
{
    return unless_null(io_output);
}

/* Acorn: 0E2BC */
result_t IO_ControlStream(void)
{
    return unless_null(io_control);
}

/* Acorn: 0E2C8 */
result_t IO_ErrorStream(void)
{
    return unless_null(io_error);
}
