/* The device "store:": files that are open. From Panos 1.40, module 48 (15102, 1556F, 1564A,
   16193). */
#include "machine.h"
#include "store_device_private.h"

enum {
    LEAST_GIVEN_BACK = 30, /* bytes, at the end of a file */
};

struct open_store_file *StoreDevice_OpenFile(uint32_t number)
{
    return &store_device.open[number - 1];
}

/* Finds a free place in the table for a file. Returns its number, or an error. Acorn: 15102 */
result_t StoreDevice_Use(address_t file)
{
    for (uint32_t i = 0; i < STORE_MOST_OPEN; i++) {
        struct open_store_file *open = &store_device.open[i];

        if (!open->in_use) {
            open->in_use = true;
            open->file = file;
            open->length = StoreDevice_File(file)->length;
            return (result_t)i + 1;
        }
    }
    return StoreDevice_Error(STORE_TOO_MANY_OPEN);
}

/* Acorn: 1556F */
static bool is_open(address_t file)
{
    for (uint32_t i = 0; i < STORE_MOST_OPEN; i++) {
        if (store_device.open[i].in_use && store_device.open[i].file == file) {
            return true;
        }
    }
    return false;
}

static result_t open_input(address_t file, const char *name, uint32_t kind)
{
    if (kind == FILE_IS_MISSING) {
        return StoreDevice_NameError(STORE_NOT_FOUND, name, STORE_PATH_SIZE);
    }
    result_t result = StoreDevice_CheckAttributes(file, STORE_CAN_READ);
    return result < 0 ? result : StoreDevice_Use(file);
}

static result_t open_update(address_t file, const char *name, uint32_t kind)
{
    if (kind == FILE_IS_MISSING) {
        return StoreDevice_NameError(STORE_NOT_FOUND, name, STORE_PATH_SIZE);
    }
    if (is_open(file)) {
        return StoreDevice_NameError(STORE_IN_USE, name, STORE_PATH_SIZE);
    }
    result_t result = StoreDevice_CheckAttributes(file, STORE_CAN_READ | STORE_CAN_WRITE);
    return result < 0 ? result : StoreDevice_Use(file);
}

/* The new file takes the place of the old one, and has its name, with the same capitals.
   FAULT: the old one may be open. See StoreDevice_Delete. */
static result_t open_output(address_t directory, address_t file, char *name, uint32_t kind,
                            int32_t size)
{
    result_t result = 0;

    if (kind != FILE_IS_MISSING) {
        result = StoreDevice_CheckAttributes(file, STORE_CAN_WRITE | STORE_NOT_LOCKED);
        String_CopyCC(StoreDevice_File(file)->name, STORE_NAME_SIZE, name, STORE_PATH_SIZE);
        if (result >= 0) {
            result = StoreDevice_Delete(directory, name, STORE_PATH_SIZE);
        }
    }
    return result < 0 ? result : StoreDevice_Create(directory, name, STORE_PATH_SIZE, size);
}

/* Opens a file, and returns its number. For output, "size" is as in StoreDevice_Create.
   Acorn: 1564A */
result_t StoreDevice_Open(uint32_t mode, int32_t size, const char *path)
{
    char name[STORE_PATH_SIZE];
    address_t directory;

    String_CopyCC(path, STORE_PATH_SIZE, name, sizeof name);
    if (name[0] == 0) {
        return StoreDevice_Error(STORE_NO_NAME);
    }
    result_t result = StoreDevice_FindDirectory(&directory, name, sizeof name);
    if (result < 0) {
        return result;
    }
    address_t file = directory;
    uint32_t kind = StoreDevice_FindIn(&file, name, sizeof name);
    if (mode == MODE_INPUT) {
        result = open_input(file, name, kind);
    } else if (mode == MODE_UPDATE) {
        result = open_update(file, name, kind);
    } else {
        result = open_output(directory, file, name, kind, size);
    }
    if (result >= 0) {
        struct open_store_file *open = StoreDevice_OpenFile((uint32_t)result);

        open->mode = mode;
        open->offset = 0;
    }
    return result;
}

/* Makes the last extent of a file end where the file does. */
static void trim(const struct open_store_file *open)
{
    address_t address;
    result_t last = StoreDevice_FindOffset(open->file, open->length - 1, &address, false);
    struct extent *extent = AT(address);

    if (last < (int32_t)extent->high - LEAST_GIVEN_BACK) {
        Store_SystemDeallocateTop(address, extent->data + (uint32_t)last + 1);
    }
    extent->high = (uint32_t)last;
}

/* Closes a file. Acorn: 16193 */
void StoreDevice_Close(struct open_store_file *open)
{
    struct store_file *file = StoreDevice_File(open->file);

    if (open->mode != MODE_INPUT) {
        if (open->length == 0) {
            StoreDevice_FreeExtents(&file->data);
        } else {
            trim(open);
        }
        file->length = open->length;
    }
    open->in_use = false;
}
