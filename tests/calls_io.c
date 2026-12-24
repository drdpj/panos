/* Makes the recorded calls of IO. calls.h explains them. */
#include "calls.h"

/* Those for devices. */
static bool call_devices(const struct call *call, uint32_t *result)
{
    const uint32_t *a = call->arguments;

    switch (call->procedure) {
    case P_IO_AddDevice:
        *result = (uint32_t)IO_AddDevice(AT(a[0]), a[1], calls_driver);
        break;
    case P_IO_RemoveDevice:
        *result = (uint32_t)IO_RemoveDevice(AT(a[0]), a[1]);
        break;
    case P_IO_DeviceType:
        *result = (uint32_t)IO_DeviceType(AT(a[0]), AT(a[1]), a[2]);
        break;
    case P_IO_FullDeviceType:
        *result = (uint32_t)IO_FullDeviceType(AT(a[0]), AT(a[1]), a[2]);
        break;
    case P_IO_SetTabs:
        *result = (uint32_t)IO_SetTabs(AT(a[0]), a[1]);
        break;
    case P_IO_GetTabs:
        *result = (uint32_t)IO_GetTabs(AT(a[0]), a[1], AT(a[2]));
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
    case P_IO_FindInput:
        *result = (uint32_t)IO_FindInput(AT(a[0]), a[1]);
        break;
    case P_IO_FindOutput:
        *result = (uint32_t)IO_FindOutput(AT(a[0]), a[1]);
        break;
    case P_IO_FindUpdate:
        *result = (uint32_t)IO_FindUpdate(AT(a[0]), a[1]);
        break;
    case P_IO_CloseStream:
        *result = (uint32_t)IO_CloseStream(a[0]);
        break;
    case P_IO_SelectInput:
        *result = (uint32_t)IO_SelectInput(a[0]);
        break;
    case P_IO_SelectOutput:
        *result = (uint32_t)IO_SelectOutput(a[0]);
        break;
    case P_IO_SelectUpdate:
        *result = (uint32_t)IO_SelectUpdate(a[0]);
        break;
    case P_IO_SetControlStream:
        *result = (uint32_t)IO_SetControlStream(a[0]);
        break;
    case P_IO_SetErrorStream:
        *result = (uint32_t)IO_SetErrorStream(a[0]);
        break;
    case P_IO_InputStream:
        *result = (uint32_t)IO_InputStream();
        break;
    case P_IO_OutputStream:
        *result = (uint32_t)IO_OutputStream();
        break;
    case P_IO_ControlStream:
        *result = (uint32_t)IO_ControlStream();
        break;
    case P_IO_ErrorStream:
        *result = (uint32_t)IO_ErrorStream();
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
    case P_IO_ReadByte:
        *result = (uint32_t)IO_ReadByte();
        break;
    case P_IO_CurrentByte:
        *result = (uint32_t)IO_CurrentByte();
        break;
    case P_IO_WriteByte:
        *result = (uint32_t)IO_WriteByte(a[0]);
        break;
    case P_IO_BlockRead:
        *result = (uint32_t)IO_BlockRead(AT(a[0]), a[1], AT(a[2]));
        break;
    case P_IO_BlockWrite:
        *result = (uint32_t)IO_BlockWrite(AT(a[0]), a[1], AT(a[2]));
        break;
    case P_IO_FlushOutput:
        *result = (uint32_t)IO_FlushOutput();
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
    case P_IO_SReadByte:
        *result = (uint32_t)IO_SReadByte(a[0]);
        break;
    case P_IO_SCurrentByte:
        *result = (uint32_t)IO_SCurrentByte(a[0]);
        break;
    case P_IO_SWriteByte:
        *result = (uint32_t)IO_SWriteByte(a[0], a[1]);
        break;
    case P_IO_SBlockRead:
        *result = (uint32_t)IO_SBlockRead(AT(a[0]), a[1], a[2], AT(a[3]));
        break;
    case P_IO_SBlockWrite:
        *result = (uint32_t)IO_SBlockWrite(AT(a[0]), a[1], a[2], AT(a[3]));
        break;
    case P_IO_SFlushOutput:
        *result = (uint32_t)IO_SFlushOutput(a[0]);
        break;
    case P_IO_GetFileOffset:
        *result = (uint32_t)IO_GetFileOffset(AT(a[0]), a[1]);
        break;
    case P_IO_SetFileOffset:
        *result = (uint32_t)IO_SetFileOffset(a[0], a[1]);
        break;
    case P_IO_BytesOutstanding:
        *result = (uint32_t)IO_BytesOutstanding(AT(a[0]), a[1]);
        break;
    case P_IO_EndOfFile:
        *result = (uint32_t)IO_EndOfFile(a[0]);
        break;
    case P_IO_StreamType:
        *result = (uint32_t)IO_StreamType(AT(a[0]), a[1]);
        break;
    case P_IO_FullStreamType:
        *result = (uint32_t)IO_FullStreamType(AT(a[0]), a[1]);
        break;
    default:
        return false;
    }
    return true;
}

/* Those that aren't for programs. */
static bool call_private(const struct call *call)
{
    switch (call->procedure) {
    case P_IO_Initialise:
        IO_Initialise();
        break;
    case P_IO_PopEnvironment:
        IO_PopEnvironment();
        break;
    case P_IO_RemoveAllDevices:
        IO_RemoveAllDevices();
        break;
    case P_Device_ResetConsole:
        Device_ResetConsole();
        break;
    default:
        return false;
    }
    return true;
}

bool calls_io(const struct call *call, uint32_t *result)
{
    if (call->procedure == P_IO_PushEnvironment) {
        *result = (uint32_t)IO_PushEnvironment();
        return true;
    }
    return call_devices(call, result) || call_streams(call, result) ||
           call_selected(call, result) || call_any(call, result) || call_private(call) ||
           calls_io_signal(call, result);
}
