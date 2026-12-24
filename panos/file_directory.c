/* File: reading a directory, for programs. From Panos 1.40, module 21. file_search.c does the work.
 */
#include "file_private.h"

/* Reads a directory. The extension is what follows the '-', or empty for all files.
   Acorn: 05C77 */
result_t File_InitDirRead(address_t *handle, const char *name, uint32_t count,
                          uint32_t with_information, uint32_t without_extensions,
                          const char *extension, uint32_t extension_count)
{
    char device[DEVICE_PART_COUNT];
    char path[FULL_NAME_COUNT];
    struct parts parts = {
        .name = device,
        .name_count = sizeof device,
        .data = path,
        .data_count = sizeof path,
    };
    result_t result = Device_Split(name, count, &parts, false, true, true);

    if (result < 0) {
        return result;
    }
    String_ConcatCC(":", 2, path, sizeof path, path, sizeof path);
    String_ConcatCC(device, sizeof device, path, sizeof path, path, sizeof path);
    return File_ReadDirectory(handle, path, sizeof path, with_information, without_extensions,
                              extension, extension_count, true);
}

static bool is_open(address_t handle)
{
    return handle != NIL && ((const struct directory *)AT(handle))->magic == MAGIC_OPEN_DIRECTORY;
}

/* Gets a file by its number, which starts at 1. Information is given only if File_InitDirRead was
   asked for it. Acorn: 05FA8 */
result_t File_GetDirEntry(char *name, uint32_t count, uint32_t *length,
                          struct directory_information *information, uint32_t index,
                          address_t handle)
{
    if (!is_open(handle)) {
        return File_Error(FILE_BAD_HANDLE);
    }
    const struct directory *directory = AT(handle);
    if (index == 0 || index > directory->count) {
        return File_Error(FILE_BAD_INDEX);
    }

    const address_t *files = AT(directory->files);
    const struct found_file *file = AT(files[index - 1]);
    const char *found_name = AT(file->name);
    uint32_t found_length = String_LengthS(found_name);
    if (found_length > count) {
        return PANOS_BUFFER_ERROR(FACILITY_FILE);
    }
    String_CopySC(found_name, name, count);
    *length = found_length;
    if (directory->with_information) {
        information->is_directory = file->kind == FILE_IS_DIRECTORY;
        information->file = file->file;
        information->date = file->date;
    }
    return 0;
}

/* Gives back a directory that was read. Acorn: 06033 */
result_t File_EndDirRead(address_t handle)
{
    if (!is_open(handle)) {
        return File_Error(FILE_BAD_HANDLE);
    }
    struct directory *directory = AT(handle);
    address_t *files = AT(directory->files);

    directory->magic = MAGIC_CLOSED_DIRECTORY;
    for (uint32_t i = 0; i < directory->count; i++) {
        File_DisposeFound(&files[i]);
    }
    if (directory->count != 0) {
        Storage_Deallocate(&directory->files);
    }
    Storage_Deallocate(&handle);
    return 0;
}
