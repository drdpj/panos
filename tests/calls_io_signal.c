/* Makes the recorded calls of IO's X versions. calls.h explains them. */
#include "calls.h"

/* Those for devices. */
static bool call_devices(const struct call *call, uint32_t *result)
{
    const uint32_t *a = call->arguments;

    switch (call->procedure) {
    case P_IO_XAddDevice:
        IO_XAddDevice(AT(a[0]), a[1], calls_driver);
        break;
    case P_IO_XRemoveDevice:
        IO_XRemoveDevice(AT(a[0]), a[1]);
        break;
    case P_IO_XDeviceType:
        IO_XDeviceType(AT(a[0]), AT(a[1]), a[2]);
        break;
    case P_IO_XFullDeviceType:
        IO_XFullDeviceType(AT(a[0]), AT(a[1]), a[2]);
        break;
    case P_IO_XSetTabs:
        IO_XSetTabs(AT(a[0]), a[1]);
        break;
    case P_IO_XGetTabs:
        *result = IO_XGetTabs(AT(a[0]), a[1]);
        break;
    default:
        return false;
    }
    return true;
}

/* Those that open, close and select. */
/* NOLINTNEXTLINE(readability-function-size): it is a table */
static bool call_streams(const struct call *call, uint32_t *result)
{
    const uint32_t *a = call->arguments;

    switch (call->procedure) {
    case P_IO_XFindInput:
        *result = IO_XFindInput(AT(a[0]), a[1]);
        break;
    case P_IO_XFindOutput:
        *result = IO_XFindOutput(AT(a[0]), a[1]);
        break;
    case P_IO_XFindUpdate:
        *result = IO_XFindUpdate(AT(a[0]), a[1]);
        break;
    case P_IO_XCloseStream:
        IO_XCloseStream(a[0]);
        break;
    case P_IO_XSelectInput:
        IO_XSelectInput(a[0]);
        break;
    case P_IO_XSelectOutput:
        IO_XSelectOutput(a[0]);
        break;
    case P_IO_XSelectUpdate:
        IO_XSelectUpdate(a[0]);
        break;
    case P_IO_XSetControlStream:
        IO_XSetControlStream(a[0]);
        break;
    case P_IO_XSetErrorStream:
        IO_XSetErrorStream(a[0]);
        break;
    case P_IO_XInputStream:
        *result = IO_XInputStream();
        break;
    case P_IO_XOutputStream:
        *result = IO_XOutputStream();
        break;
    case P_IO_XControlStream:
        *result = IO_XControlStream();
        break;
    case P_IO_XErrorStream:
        *result = IO_XErrorStream();
        break;
    default:
        return false;
    }
    return true;
}

/* Those that read and write the selected streams. */
static bool call_selected(const struct call *call, uint32_t *result)
{
    const uint32_t *a = call->arguments;

    switch (call->procedure) {
    case P_IO_XReadByte:
        *result = IO_XReadByte();
        break;
    case P_IO_XCurrentByte:
        *result = IO_XCurrentByte();
        break;
    case P_IO_XWriteByte:
        IO_XWriteByte(a[0]);
        break;
    case P_IO_XBlockRead:
        *result = IO_XBlockRead(a[0], AT(a[1]));
        break;
    case P_IO_XBlockWrite:
        IO_XBlockWrite(a[0], AT(a[1]));
        break;
    case P_IO_XFlushOutput:
        IO_XFlushOutput();
        break;
    default:
        return false;
    }
    return true;
}

/* Those that use any stream. */
/* NOLINTNEXTLINE(readability-function-size): it is a table */
static bool call_any(const struct call *call, uint32_t *result)
{
    const uint32_t *a = call->arguments;

    switch (call->procedure) {
    case P_IO_XSReadByte:
        *result = IO_XSReadByte(a[0]);
        break;
    case P_IO_XSCurrentByte:
        *result = IO_XSCurrentByte(a[0]);
        break;
    case P_IO_XSWriteByte:
        IO_XSWriteByte(a[0], a[1]);
        break;
    case P_IO_XSBlockRead:
        *result = IO_XSBlockRead(a[0], a[1], AT(a[2]));
        break;
    case P_IO_XSBlockWrite:
        IO_XSBlockWrite(a[0], a[1], AT(a[2]));
        break;
    case P_IO_XSFlushOutput:
        IO_XSFlushOutput(a[0]);
        break;
    case P_IO_XGetFileOffset:
        *result = IO_XGetFileOffset(a[0]);
        break;
    case P_IO_XSetFileOffset:
        IO_XSetFileOffset(a[0], a[1]);
        break;
    case P_IO_XBytesOutstanding:
        *result = IO_XBytesOutstanding(a[0]);
        break;
    case P_IO_XEndOfFile:
        *result = IO_XEndOfFile(a[0]);
        break;
    case P_IO_XStreamType:
        IO_XStreamType(AT(a[0]), a[1]);
        break;
    case P_IO_XFullStreamType:
        IO_XFullStreamType(AT(a[0]), a[1]);
        break;
    default:
        return false;
    }
    return true;
}

bool calls_io_signal(const struct call *call, uint32_t *result)
{
    return call_devices(call, result) || call_streams(call, result) ||
           call_selected(call, result) || call_any(call, result);
}
