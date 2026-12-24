/* Makes the recorded calls of File. calls.h explains them. */
#include "calls.h"

/* What a visitor does. Its argument has a byte for each of these: which visit should fail, and in
   which an event comes, or 0. */
static uint32_t visits;

static result_t end_visit(uintptr_t argument)
{
    visits++;
    if (visits == (argument >> 8 & 255)) {
        handler_event_waiting = 1;
        handler_event_error = PANOS_ERROR(FACILITY_IO, IO_ESCAPE);
    }
    return visits == (argument & 255) ? PANOS_ERROR(FACILITY_IO, IO_NO_ROOM) : 0;
}

/* Records the name. */
static void record(char kind, const char *name, uint32_t count)
{
    calls_write((uint8_t)kind);
    for (uint32_t i = 0; i < count; i++) {
        calls_write((uint8_t)name[i]);
    }
    calls_write('|');
}

static result_t visit(const char *name, uint32_t count, uintptr_t argument)
{
    record('V', name, count);
    return end_visit(argument);
}

static result_t visit_with_information(const char *name, uint32_t count,
                                       const struct directory_information *information,
                                       uintptr_t argument)
{
    const uint8_t *bytes = (const uint8_t *)information;

    record('W', name, count);
    for (uint32_t i = 0; i < sizeof *information; i++) {
        calls_write(bytes[i]);
    }
    return end_visit(argument);
}

/* Those that return errors. */
/* NOLINTNEXTLINE(readability-function-size): it is a table */
static bool call_file(const struct call *call, uint32_t *result)
{
    const uint32_t *a = call->arguments;

    switch (call->procedure) {
    case P_File_Logon:
        *result = (uint32_t)File_Logon(AT(a[0]), a[1], AT(a[2]), a[3]);
        break;
    case P_File_Logoff:
        *result = (uint32_t)File_Logoff(AT(a[0]), a[1], AT(a[2]), a[3]);
        break;
    case P_File_SetWorkingDirectory:
        *result = (uint32_t)File_SetWorkingDirectory(AT(a[0]), a[1]);
        break;
    case P_File_GetWorkingDirectory:
        *result = (uint32_t)File_GetWorkingDirectory(AT(a[0]), a[1], AT(a[2]));
        break;
    case P_File_CreateFile:
        *result = (uint32_t)File_CreateFile(AT(a[0]), a[1], a[2]);
        break;
    case P_File_CreateDirectory:
        *result = (uint32_t)File_CreateDirectory(AT(a[0]), a[1]);
        break;
    case P_File_DeleteFile:
        *result = (uint32_t)File_DeleteFile(AT(a[0]), a[1]);
        break;
    case P_File_RenameFile:
        *result = (uint32_t)File_RenameFile(AT(a[0]), a[1], AT(a[2]), a[3]);
        break;
    case P_File_LoadFile:
        *result = (uint32_t)File_LoadFile(AT(a[0]), a[1], a[2], a[3]);
        break;
    case P_File_SaveFile:
        *result = (uint32_t)File_SaveFile(AT(a[0]), a[1], a[2], a[3]);
        break;
    case P_File_GetFileInformation:
        *result = (uint32_t)File_GetFileInformation(AT(a[0]), AT(a[1]), AT(a[2]), a[3]);
        break;
    case P_File_SetFileInformation:
        *result = (uint32_t)File_SetFileInformation(AT(a[0]), a[1], AT(a[2]), AT(a[3]));
        break;
    case P_File_SetDateStamp:
        *result = (uint32_t)File_SetDateStamp(AT(a[0]), a[1], AT(a[2]));
        break;
    case P_File_GetDateStamp:
        *result = (uint32_t)File_GetDateStamp(AT(a[0]), AT(a[1]), a[2]);
        break;
    case P_File_Touch:
        *result = (uint32_t)File_Touch(AT(a[0]), a[1]);
        break;
    case P_File_StoreFileAddress:
        *result = (uint32_t)File_StoreFileAddress(AT(a[0]), AT(a[1]), AT(a[2]), a[3]);
        break;
    case P_File_PhysicalFileName:
        *result = (uint32_t)File_PhysicalFileName(AT(a[0]), a[1], AT(a[2]), AT(a[3]), a[4],
                                                  AT(a[5]), AT(a[6]), a[7]);
        break;
    case P_File_IsWild:
        *result = File_IsWild(AT(a[0]), a[1]);
        break;
    case P_File_FileReplace:
        *result = (uint32_t)File_FileReplace(AT(a[0]), a[1], AT(a[2]), AT(a[3]), a[4], AT(a[5]),
                                             a[6], AT(a[7]), a[8]);
        break;
    case P_File_InitDirRead:
        *result = (uint32_t)File_InitDirRead(AT(a[0]), AT(a[1]), a[2], a[3], a[4], AT(a[5]), a[6]);
        break;
    case P_File_GetDirEntry:
        *result = (uint32_t)File_GetDirEntry(AT(a[0]), a[1], AT(a[2]), AT(a[3]), a[4], a[5]);
        break;
    case P_File_EndDirRead:
        *result = (uint32_t)File_EndDirRead(a[0]);
        break;
    case P_File_CheckName:
        *result = (uint32_t)File_CheckName(AT(a[0]), a[1], a[2] != 0);
        break;
    case P_File_PhysicalDirRead:
        *result = (uint32_t)File_PhysicalDirRead(AT(a[0]), a[1], visit, a[3]);
        break;
    case P_File_PhysicalDirReadWithInfo:
        *result =
            (uint32_t)File_PhysicalDirReadWithInfo(AT(a[0]), a[1], visit_with_information, a[3]);
        break;
    case P_File_Expand:
        *result = (uint32_t)File_Expand(AT(a[0]), a[1], visit, a[3], a[4]);
        break;
    case P_File_ExpandWithInfo:
        *result = (uint32_t)File_ExpandWithInfo(AT(a[0]), a[1], visit_with_information, a[3], a[4]);
        break;
    default:
        return false;
    }
    return true;
}

/* Makes a call of File or Wild. */
bool calls_file(const struct call *call, uint32_t *result)
{
    visits = 0;
    return call_file(call, result) || calls_file_signal(call, result) || calls_wild(call, result);
}
