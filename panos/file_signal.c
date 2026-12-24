/* File: the same procedures, but an error is signalled and not returned. From Panos 1.40,
 * module 54. */
#include "file.h"

/* Acorn: 16F1C */
void File_XLogon(const char *device, uint32_t count, const char *user, uint32_t user_count)
{
    result_t result = File_Logon(device, count, user, user_count);

    if (result < 0) {
        Handler_SystemSignal(result, 4);
    }
}

/* Acorn: 16F3D */
void File_XLogoff(const char *device, uint32_t count, const char *user, uint32_t user_count)
{
    result_t result = File_Logoff(device, count, user, user_count);

    if (result < 0) {
        Handler_SystemSignal(result, 4);
    }
}

/* Acorn: 16F5E */
void File_XSetWorkingDirectory(const char *name, uint32_t count)
{
    result_t result = File_SetWorkingDirectory(name, count);

    if (result < 0) {
        Handler_SystemSignal(result, 2);
    }
}

/* Acorn: 16F79 */
uint32_t File_XGetWorkingDirectory(char *name, uint32_t count)
{
    uint32_t length = 0;
    result_t result = File_GetWorkingDirectory(name, count, &length);

    if (result < 0) {
        Handler_SystemSignal(result, 2);
    }
    return length;
}

/* Acorn: 16F9A */
void File_XCreateFile(const char *name, uint32_t count, uint32_t length)
{
    result_t result = File_CreateFile(name, count, length);

    if (result < 0) {
        Handler_SystemSignal(result, 3);
    }
}

/* Acorn: 16FB8 */
void File_XCreateDirectory(const char *name, uint32_t count)
{
    result_t result = File_CreateDirectory(name, count);

    if (result < 0) {
        Handler_SystemSignal(result, 2);
    }
}

/* Acorn: 16FD3 */
void File_XDeleteFile(const char *name, uint32_t count)
{
    result_t result = File_DeleteFile(name, count);

    if (result < 0) {
        Handler_SystemSignal(result, 2);
    }
}

/* Acorn: 16FEE */
void File_XRenameFile(const char *old_name, uint32_t old_count, const char *new_name,
                      uint32_t new_count)
{
    result_t result = File_RenameFile(old_name, old_count, new_name, new_count);

    if (result < 0) {
        Handler_SystemSignal(result, 4);
    }
}

/* Acorn: 1700F */
void File_XLoadFile(const char *name, uint32_t count, uint32_t length, address_t address)
{
    result_t result = File_LoadFile(name, count, length, address);

    if (result < 0) {
        Handler_SystemSignal(result, 4);
    }
}

/* Acorn: 17030 */
void File_XSaveFile(const char *name, uint32_t count, uint32_t length, address_t address)
{
    result_t result = File_SaveFile(name, count, length, address);

    if (result < 0) {
        Handler_SystemSignal(result, 4);
    }
}

/* Acorn: 17051 */
uint32_t File_XGetFileInformation(struct file_information *information, struct time_stamp *date,
                                  const char *name, uint32_t count)
{
    result_t result = File_GetFileInformation(information, date, name, count);

    if (result < 0) {
        Handler_SystemSignal(result, 4);
    }
    return (uint32_t)result;
}

/* Acorn: 17074 */
uint32_t File_XSetFileInformation(const char *name, uint32_t count,
                                  const struct file_information *information,
                                  const struct time_stamp *date)
{
    result_t result = File_SetFileInformation(name, count, information, date);

    if (result < 0) {
        Handler_SystemSignal(result, 4);
    }
    return (uint32_t)result;
}

/* Acorn: 17097 */
void File_XSetDateStamp(const char *name, uint32_t count, const struct time_stamp *date)
{
    result_t result = File_SetDateStamp(name, count, date);

    if (result < 0) {
        Handler_SystemSignal(result, 3);
    }
}

/* Acorn: 170B5 */
void File_XGetDateStamp(struct time_stamp *date, const char *name, uint32_t count)
{
    result_t result = File_GetDateStamp(date, name, count);

    if (result < 0) {
        Handler_SystemSignal(result, 3);
    }
}

/* Acorn: 170D3 */
void File_XTouch(const char *name, uint32_t count)
{
    result_t result = File_Touch(name, count);

    if (result < 0) {
        Handler_SystemSignal(result, 2);
    }
}

/* Acorn: 170EE */
uint32_t File_XPhysicalDirRead(const char *name, uint32_t count, file_visitor_t visitor,
                               uintptr_t argument)
{
    result_t result = File_PhysicalDirRead(name, count, visitor, argument);

    if (result < 0) {
        Handler_SystemSignal(result, 4);
    }
    return (uint32_t)result;
}

/* Acorn: 17111 */
uint32_t File_XPhysicalDirReadWithInfo(const char *name, uint32_t count,
                                       file_information_visitor_t visitor, uintptr_t argument)
{
    result_t result = File_PhysicalDirReadWithInfo(name, count, visitor, argument);

    if (result < 0) {
        Handler_SystemSignal(result, 4);
    }
    return (uint32_t)result;
}

/* Acorn: 17134 */
uint32_t File_XPhysicalFileName(char *device, uint32_t device_count, char *path,
                                uint32_t path_count, uint32_t *path_length, const char *name,
                                uint32_t count)
{
    uint32_t length = 0;
    result_t result = File_PhysicalFileName(device, device_count, &length, path, path_count,
                                            path_length, name, count);

    if (result < 0) {
        Handler_SystemSignal(result, 7);
    }
    return length;
}

/* Acorn: 17165 */
address_t File_XStoreFileAddress(uint32_t *length, const char *name, uint32_t count)
{
    address_t address = 0;
    result_t result = File_StoreFileAddress(&address, length, name, count);

    if (result < 0) {
        Handler_SystemSignal(result, 3);
    }
    return address;
}

/* Acorn: 1718A */
uint32_t File_XInitDirRead(address_t *handle, const char *name, uint32_t count,
                           uint32_t with_information, uint32_t without_extensions,
                           const char *extension, uint32_t extension_count)
{
    result_t result = File_InitDirRead(handle, name, count, with_information, without_extensions,
                                       extension, extension_count);

    if (result < 0) {
        Handler_SystemSignal(result, 7);
    }
    return (uint32_t)result;
}

/* Acorn: 171B7 */
uint32_t File_XGetDirEntry(char *name, uint32_t count, struct directory_information *information,
                           uint32_t index, address_t handle)
{
    uint32_t length = 0;
    result_t result = File_GetDirEntry(name, count, &length, information, index, handle);

    if (result < 0) {
        Handler_SystemSignal(result, 5);
    }
    return length;
}

/* Acorn: 171E1 */
void File_XEndDirRead(address_t handle)
{
    result_t result = File_EndDirRead(handle);

    if (result < 0) {
        Handler_SystemSignal(result, 1);
    }
}

/* Acorn: 171F9 */
uint32_t File_XExpand(const char *name, uint32_t count, file_visitor_t visitor, uintptr_t argument,
                      uint32_t without_extensions)
{
    result_t result = File_Expand(name, count, visitor, argument, without_extensions);

    if (result < 0) {
        Handler_SystemSignal(result, 5);
    }
    return (uint32_t)result;
}

/* Acorn: 1721F */
uint32_t File_XExpandWithInfo(const char *name, uint32_t count, file_information_visitor_t visitor,
                              uintptr_t argument, uint32_t without_extensions)
{
    result_t result = File_ExpandWithInfo(name, count, visitor, argument, without_extensions);

    if (result < 0) {
        Handler_SystemSignal(result, 5);
    }
    return (uint32_t)result;
}

/* Acorn: 17245 */
uint32_t File_XFileReplace(char *text, uint32_t count, const char *old, uint32_t old_count,
                           const char *name, uint32_t name_count, const char *new,
                           uint32_t new_count)
{
    uint32_t length = 0;
    result_t result =
        File_FileReplace(text, count, &length, old, old_count, name, name_count, new, new_count);

    if (result < 0) {
        Handler_SystemSignal(result, 8);
    }
    return length;
}
