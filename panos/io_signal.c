/* IO: the X versions. From Panos 1.40, module 40 (131A0 to 13593).
   Each does the same as the procedure without the X, but signals an error to the program and does
   not return it. */
#include "io.h"

/* Signals a result if it is an error, and otherwise returns it. "arguments" is how many words of
   arguments the program gave. */
static uint32_t signal_error(result_t result, uint32_t arguments)
{
    if (result < 0) {
        Handler_SystemSignal(result, arguments);
    }
    return (uint32_t)result;
}

/* Acorn: 131A0 */
void IO_XAddDevice(const char *name, uint32_t count, driver_t driver)
{
    (void)signal_error(IO_AddDevice(name, count, driver), 3);
}

/* Acorn: 131BE */
void IO_XRemoveDevice(const char *name, uint32_t count)
{
    (void)signal_error(IO_RemoveDevice(name, count), 2);
}

/* Acorn: 134DB */
void IO_XDeviceType(struct device_type *type, const char *name, uint32_t count)
{
    (void)signal_error(IO_DeviceType(type, name, count), 3);
}

/* Acorn: 134F9 */
void IO_XFullDeviceType(struct device_type *type, const char *name, uint32_t count)
{
    (void)signal_error(IO_FullDeviceType(type, name, count), 3);
}

/* Acorn: 1354D */
void IO_XSetTabs(const char *stops, uint32_t count)
{
    (void)signal_error(IO_SetTabs(stops, count), 2);
}

/* Returns the length of the string. Acorn: 13568 */
uint32_t IO_XGetTabs(char *stops, uint32_t count)
{
    uint32_t length = 0;

    (void)signal_error(IO_GetTabs(stops, count, &length), 2);
    return length;
}

/* Acorn: 131D9 */
stream_t IO_XFindInput(const char *name, uint32_t count)
{
    return signal_error(IO_FindInput(name, count), 2);
}

/* Acorn: 131F6 */
stream_t IO_XFindOutput(const char *name, uint32_t count)
{
    return signal_error(IO_FindOutput(name, count), 2);
}

/* Acorn: 13213 */
stream_t IO_XFindUpdate(const char *name, uint32_t count)
{
    return signal_error(IO_FindUpdate(name, count), 2);
}

/* Acorn: 13230 */
void IO_XCloseStream(stream_t stream)
{
    (void)signal_error(IO_CloseStream(stream), 1);
}

/* Acorn: 13248 */
void IO_XSelectInput(stream_t stream)
{
    (void)signal_error(IO_SelectInput(stream), 1);
}

/* Acorn: 13260 */
void IO_XSelectOutput(stream_t stream)
{
    (void)signal_error(IO_SelectOutput(stream), 1);
}

/* Acorn: 13278 */
void IO_XSelectUpdate(stream_t stream)
{
    (void)signal_error(IO_SelectUpdate(stream), 1);
}

/* Acorn: 13290 */
void IO_XSetControlStream(stream_t stream)
{
    (void)signal_error(IO_SetControlStream(stream), 1);
}

/* Acorn: 132A8 */
void IO_XSetErrorStream(stream_t stream)
{
    (void)signal_error(IO_SetErrorStream(stream), 1);
}

/* Acorn: 132C0 */
stream_t IO_XInputStream(void)
{
    return signal_error(IO_InputStream(), 0);
}

/* Acorn: 132D7 */
stream_t IO_XOutputStream(void)
{
    return signal_error(IO_OutputStream(), 0);
}

/* Acorn: 132EE */
stream_t IO_XControlStream(void)
{
    return signal_error(IO_ControlStream(), 0);
}

/* Acorn: 13305 */
stream_t IO_XErrorStream(void)
{
    return signal_error(IO_ErrorStream(), 0);
}

/* Acorn: 13334 */
uint32_t IO_XReadByte(void)
{
    return signal_error(IO_ReadByte(), 0);
}

/* Acorn: 1334B */
uint32_t IO_XCurrentByte(void)
{
    return signal_error(IO_CurrentByte(), 0);
}

/* Acorn: 1331C */
void IO_XWriteByte(uint32_t byte)
{
    (void)signal_error(IO_WriteByte(byte), 1);
}

/* Acorn: 13362 */
uint32_t IO_XBlockRead(uint32_t length, void *buffer)
{
    uint32_t done = 0;

    (void)signal_error(IO_BlockRead(&done, length, buffer), 2);
    return done;
}

/* Unlike BlockWrite, this does not say how much was written. Acorn: 13383 */
void IO_XBlockWrite(uint32_t length, const void *buffer)
{
    uint32_t done = 0;

    (void)signal_error(IO_BlockWrite(&done, length, buffer), 2);
}

/* Acorn: 1348C */
void IO_XFlushOutput(void)
{
    (void)signal_error(IO_FlushOutput(), 0);
}

/* Acorn: 133BC */
uint32_t IO_XSReadByte(stream_t stream)
{
    return signal_error(IO_SReadByte(stream), 1);
}

/* Acorn: 133D6 */
uint32_t IO_XSCurrentByte(stream_t stream)
{
    return signal_error(IO_SCurrentByte(stream), 1);
}

/* Acorn: 133A1 */
void IO_XSWriteByte(stream_t stream, uint32_t byte)
{
    (void)signal_error(IO_SWriteByte(stream, byte), 2);
}

/* Acorn: 133F0 */
uint32_t IO_XSBlockRead(stream_t stream, uint32_t length, void *buffer)
{
    uint32_t done = 0;

    (void)signal_error(IO_SBlockRead(&done, stream, length, buffer), 3);
    return done;
}

/* Unlike SBlockWrite, this does not say how much was written. Acorn: 13414 */
void IO_XSBlockWrite(stream_t stream, uint32_t length, const void *buffer)
{
    uint32_t done = 0;

    (void)signal_error(IO_SBlockWrite(&done, stream, length, buffer), 3);
}

/* Acorn: 134A1 */
void IO_XSFlushOutput(stream_t stream)
{
    (void)signal_error(IO_SFlushOutput(stream), 1);
}

/* Acorn: 13435 */
uint32_t IO_XGetFileOffset(stream_t stream)
{
    uint32_t offset = 0;

    (void)signal_error(IO_GetFileOffset(&offset, stream), 1);
    return offset;
}

/* Acorn: 13453 */
void IO_XSetFileOffset(stream_t stream, uint32_t offset)
{
    (void)signal_error(IO_SetFileOffset(stream, offset), 2);
}

/* Acorn: 1346E */
uint32_t IO_XBytesOutstanding(stream_t stream)
{
    uint32_t available = 0;

    (void)signal_error(IO_BytesOutstanding(&available, stream), 1);
    return available;
}

/* Acorn: 134B9 */
bool IO_XEndOfFile(stream_t stream)
{
    return signal_error(IO_EndOfFile(stream), 1) == 1;
}

/* Acorn: 13517 */
void IO_XStreamType(struct device_type *type, stream_t stream)
{
    (void)signal_error(IO_StreamType(type, stream), 2);
}

/* Acorn: 13532 */
void IO_XFullStreamType(struct device_type *type, stream_t stream)
{
    (void)signal_error(IO_FullStreamType(type, stream), 2);
}
