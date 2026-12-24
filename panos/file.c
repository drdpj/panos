/* File: what can be done with one file or directory. From Panos 1.40, module 21 (047C4 to 06E2B).

   Nearly all the work is done by the driver of the device. Each has a function for it, and a
   parameter that is an array of words.

   The rest of File is in the other files that begin with "file_".

   Not here: the way that extensions are kept on a DFS disc, which has no directories. The global
   strings "File$dfs:-mod" and "File$-mod" said how, and File_InitDirRead looked for all of them.
   They are at 05172 to 05616, 0576E to 059BE, 05AF2 to 05B80, 05EC4 to 05F83 and 0669F. */
#include "file_private.h"

enum {
    DIRECTORY_FILES = 50, /* how many files a new directory should have room for */
};

/* ---- The working directory ---- */

/* Its device becomes the one for names that have none. Acorn: 04AF3 */
result_t File_SetWorkingDirectory(const char *name, uint32_t count)
{
    address_t device;
    result_t result = File_CallDevice(&device, DRIVER_SET_DIRECTORY, name, count, 0, true);

    if (result >= 0) {
        Device_SetDefault(device);
    }
    return result;
}

/* Acorn: 04B1B */
result_t File_GetWorkingDirectory(char *name, uint32_t count, uint32_t *length)
{
    struct driver_text text = {name, count};
    result_t result = File_CallDriver(DRIVER_GET_DIRECTORY, "", 1, &text, true);

    *length = text.count;
    return result;
}

/* ---- Making, deleting and renaming ---- */

/* Makes a file whose contents can be anything. Acorn: 04B5B */
result_t File_CreateFile(const char *name, uint32_t count, uint32_t length)
{
    return File_CallDriver(DRIVER_CREATE_FILE, name, count, &length, true);
}

/* A directory's name can't have an extension. Acorn: 04B82 */
result_t File_CreateDirectory(const char *name, uint32_t count)
{
    uint32_t files = DIRECTORY_FILES;
    uint32_t dash = 0;

    if (String_FindC(name, count, '-', &dash)) {
        return File_NameError(FILE_ILLEGAL_NAME, name, count);
    }
    return File_CallDriver(DRIVER_CREATE_DIRECTORY, name, count, &files, true);
}

/* Deletes a file or an empty directory. Acorn: 04BCE */
result_t File_DeleteFile(const char *name, uint32_t count)
{
    return File_CallDriver(DRIVER_DELETE, name, count, 0, true);
}

/* Both names must be on the same device. Acorn: 04BE4 */
result_t File_RenameFile(const char *old_name, uint32_t old_count, const char *new_name,
                         uint32_t new_count)
{
    char new_device[DEVICE_PART_COUNT];
    char new_data[DATA_PART_COUNT];
    struct parts parts = {
        .name = new_device,
        .name_count = sizeof new_device,
        .data = new_data,
        .data_count = sizeof new_data,
    };
    result_t result = Device_Split(new_name, new_count, &parts, false, true, true);

    if (result < 0) {
        return result;
    }

    char old_device[DEVICE_PART_COUNT];
    char old_data[DATA_PART_COUNT];
    address_t device = parts.device;
    parts.name = old_device;
    parts.data = old_data;
    result = Device_Split(old_name, old_count, &parts, false, true, true);
    if (result < 0) {
        return result;
    }
    if (device != parts.device) {
        return File_Error(FILE_OTHER_DEVICE);
    }

    struct driver_text text = {new_data, String_LengthC(new_data, sizeof new_data)};
    const struct device *found = AT(device);
    return PROCEDURE_AT(driver_t, found->driver)(DRIVER_RENAME, old_device, sizeof old_device,
                                                 old_data, sizeof old_data, &text);
}

/* ---- Whole files ---- */

/* The length must be right, as File_GetFileInformation gives it. Acorn: 04CA1 */
result_t File_LoadFile(const char *name, uint32_t count, uint32_t length, address_t address)
{
    struct driver_block block = {address, length};

    return File_CallDriver(DRIVER_LOAD, name, count, &block, true);
}

/* Acorn: 04CCD */
result_t File_SaveFile(const char *name, uint32_t count, uint32_t length, address_t address)
{
    struct driver_block block = {address, length};

    return File_CallDriver(DRIVER_SAVE, name, count, &block, true);
}

/* Finds where a file is in memory. Only a device that keeps its files there can say.
   Acorn: 05110 */
result_t File_StoreFileAddress(address_t *address, uint32_t *length, const char *name,
                               uint32_t count)
{
    /* DIFFERENT: if this fails, the original gives whatever was on the stack. */
    struct driver_block block = {0, 0};
    result_t result = File_CallDriver(DRIVER_FILE_ADDRESS, name, count, &block, true);

    *address = block.address;
    *length = block.length;
    return result;
}

/* ---- Information ---- */

/* Returns 1 for a file and 2 for a directory. Acorn: 04CF9 */
result_t File_Information(struct file_information *information, struct time_stamp *date,
                          const char *name, uint32_t count, bool logical)
{
    struct driver_information found;
    result_t result = File_CallDriver(DRIVER_GET_INFORMATION, name, count, &found, logical);

    if (result < 0) {
        return result;
    }
    date->low = found.date[0];
    date->high = found.date[1];
    information->load = found.load;
    information->execute = found.execute;
    information->length = found.length;
    information->attributes = found.attributes;
    return (result_t)found.kind;
}

/* What a name is, as the disc has it: 1 for a file, 2 for a directory, and 0 if there is none.
   Acorn: 05142 */
uint32_t File_Kind(const char *name, uint32_t count)
{
    struct driver_information found;

    if (File_CallDriver(DRIVER_GET_INFORMATION, name, count, &found, false) < 0) {
        return FILE_IS_MISSING;
    }
    return found.kind;
}

/* Acorn: 04D4C */
result_t File_GetFileInformation(struct file_information *information, struct time_stamp *date,
                                 const char *name, uint32_t count)
{
    return File_Information(information, date, name, count, true);
}

/* The length can't be changed. Acorn: 04D63 */
result_t File_SetFileInformation(const char *name, uint32_t count,
                                 const struct file_information *information,
                                 const struct time_stamp *date)
{
    struct driver_information changed = {
        .length = information->length,
        .attributes = information->attributes,
        .date = {date->low, date->high},
        .load = information->load,
        .execute = information->execute,
    };

    return File_CallDriver(DRIVER_SET_INFORMATION, name, count, &changed, true);
}

/* Acorn: 04DA7 */
result_t File_SetDateStamp(const char *name, uint32_t count, const struct time_stamp *date)
{
    struct file_information information;
    struct time_stamp old_date;
    result_t result = File_GetFileInformation(&information, &old_date, name, count);

    if (result < 0) {
        return result;
    }
    return File_SetFileInformation(name, count, &information, date);
}

/* Returns what File_GetFileInformation does. Acorn: 04DE4 */
result_t File_GetDateStamp(struct time_stamp *date, const char *name, uint32_t count)
{
    struct file_information information;

    return File_GetFileInformation(&information, date, name, count);
}

/* Gives a file the date now. Acorn: 04E05 */
result_t File_Touch(const char *name, uint32_t count)
{
    struct time_stamp now;
    result_t result = TimeAndDate_BinaryTime(&now);

    return result < 0 ? result : File_SetDateStamp(name, count, &now);
}
