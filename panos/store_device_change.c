/* The device "store:": making, deleting and renaming files. From Panos 1.40, module 48 (151F9 to
   1542D, and 15C72). */
#include "machine.h"
#include "store_device_private.h"

static bool is_too_long(const char *name, uint32_t count)
{
    return String_LengthC(name, count) >= STORE_NAME_SIZE;
}

/* ---- The list of a directory ---- */

static void add_to(address_t directory, address_t file)
{
    struct store_file *outside = StoreDevice_File(directory);

    StoreDevice_File(file)->next = outside->contents;
    outside->contents = file;
}

static void take_from(address_t directory, address_t file)
{
    address_t *link = &StoreDevice_File(directory)->contents;

    while (*link != file) {
        link = &StoreDevice_File(*link)->next;
    }
    *link = StoreDevice_File(file)->next;
}

/* ---- Making ---- */

/* Makes a file with room for "size" bytes, or for as many as an extent has if that is negative.
   Then opens it, and returns its number.
   FAULT: if the name is too long, the store for the file isn't given back. If too many files are
   open, that is an error, but the new file stays. Acorn: 151F9 */
result_t StoreDevice_Create(address_t directory, const char *name, uint32_t count, int32_t size)
{
    address_t found = directory;
    address_t data;
    address_t address;

    if (StoreDevice_FindIn(&found, name, count) != FILE_IS_MISSING) {
        return StoreDevice_NameError(STORE_EXISTS, name, count);
    }
    result_t result = StoreDevice_NewExtent(&data, size);
    if (result < 0) {
        return result;
    }
    if (Store_SystemAllocate(&address, sizeof(struct store_file)) < 0) {
        StoreDevice_FreeExtents(&data);
        return StoreDevice_Error(STORE_NO_ROOM);
    }
    if (is_too_long(name, count)) {
        return StoreDevice_NameError(STORE_LONG_NAME, name, count);
    }
    struct store_file *file = StoreDevice_File(address);
    String_CopyCC(name, count, file->name, sizeof file->name);
    file->data = data;
    file->contents = NIL;
    add_to(directory, address);
    file->attributes = STORE_CAN_READ | STORE_CAN_WRITE | STORE_NOT_LOCKED;
    (void)TimeAndDate_BinaryTime(&file->date);
    file->load = 0;
    file->execute = 0;
    file->length = 0;
    return StoreDevice_Use(address);
}

/* Makes a directory.
   FAULT: it is locked from the start, so it can't be deleted or renamed until its attributes are
   changed.
   FAULT: if the clock isn't set, that error is returned, though the directory has been made.
   Acorn: 1536C */
result_t StoreDevice_CreateDirectory(const char *path)
{
    char name[STORE_PATH_SIZE];
    address_t outside;

    String_CopyCC(path, STORE_PATH_SIZE, name, sizeof name);
    result_t result = StoreDevice_FindDirectory(&outside, name, sizeof name);
    if (result < 0) {
        return result;
    }
    address_t found = outside;
    if (StoreDevice_FindIn(&found, name, sizeof name) != FILE_IS_MISSING) {
        return StoreDevice_NameError(STORE_DIRECTORY_EXISTS, name, sizeof name);
    }
    address_t address = StoreDevice_NewDirectory();
    if (address == NIL) {
        return StoreDevice_Error(STORE_NO_ROOM);
    }
    if (is_too_long(name, sizeof name)) {
        return StoreDevice_NameError(STORE_LONG_NAME, name, sizeof name);
    }
    struct store_file *directory = StoreDevice_File(address);
    directory->magic = STORE_DIRECTORY_USED;
    String_CopyCC(name, sizeof name, directory->name, sizeof directory->name);
    directory->data = NIL;
    directory->contents = store_device.root;
    add_to(outside, address);
    directory->attributes = 0;
    directory->length = 0;
    directory->load = 0;
    directory->execute = 0;
    return TimeAndDate_BinaryTime(&directory->date);
}

/* ---- Deleting ---- */

/* Deletes a file, or a directory with nothing in it.
   FAULT: a file that is open is deleted too. Its stream then uses store that may belong to
   something else. Acorn: 152AF */
result_t StoreDevice_Delete(address_t directory, const char *name, uint32_t count)
{
    address_t address = directory;
    uint32_t kind = StoreDevice_FindIn(&address, name, count);

    if (kind == FILE_IS_MISSING) {
        return StoreDevice_NameError(STORE_NOT_FOUND, name, count);
    }
    result_t result = StoreDevice_CheckAttributes(address, STORE_NOT_LOCKED);
    if (result < 0) {
        return result;
    }
    struct store_file *file = StoreDevice_File(address);
    if (file->contents != NIL && file->contents != store_device.root) {
        return StoreDevice_NameError(STORE_NOT_EMPTY, name, count);
    }
    if (kind == FILE_IS_DIRECTORY && StoreDevice_HasCurrent(store_device.last_path)) {
        return StoreDevice_Error(STORE_CURRENT_DELETED);
    }
    take_from(directory, address);
    if (kind == FILE_IS_DIRECTORY) {
        StoreDevice_FreeDirectory(address);
    } else {
        StoreDevice_FreeExtents(&file->data);
        Store_SystemDeallocate(address);
    }
    return 0;
}

/* ---- Renaming ---- */

/* Can this be renamed? Neither the current directory nor one that it is in can. */
static result_t check_rename(address_t file, uint32_t kind, const char *path,
                             const struct driver_text *new_name)
{
    uint32_t dash = 0;

    if (kind == FILE_IS_MISSING) {
        return StoreDevice_NameError(STORE_OBJECT_NOT_FOUND, path, STORE_PATH_SIZE);
    }
    if (kind == FILE_IS_DIRECTORY && StoreDevice_HasCurrent(path)) {
        return StoreDevice_Error(STORE_CURRENT_RENAMED);
    }
    if (kind == FILE_IS_DIRECTORY && String_FindS(new_name->text, '-', &dash)) {
        return StoreDevice_NameError(STORE_ILLEGAL_NAME, new_name->text,
                                     String_LengthS(new_name->text) + 1);
    }
    return StoreDevice_CheckAttributes(file, STORE_NOT_LOCKED);
}

/* Renames a file or directory, which can move it to another directory.
   FAULT: a directory can be moved inside itself. Then nothing can reach it any more.
   FAULT: a new name of more than 16 characters stops the program. Acorn: 15C72 */
result_t StoreDevice_Rename(const char *path, const struct driver_text *new_name)
{
    char name[STORE_PATH_SIZE];
    address_t from;
    address_t file;
    address_t to;
    result_t result = StoreDevice_Find(&from, &file, path, STORE_PATH_SIZE);

    if (result >= 0) {
        result = check_rename(file, (uint32_t)result, path, new_name);
    }
    if (result >= 0) {
        String_CopySC(new_name->text, name, sizeof name);
        result = StoreDevice_WholePath(name, sizeof name, name);
    }
    if (result >= 0) {
        result = StoreDevice_FindDirectory(&to, name, sizeof name);
    }
    if (result < 0) {
        return result;
    }
    address_t found = to;
    if (StoreDevice_FindIn(&found, name, sizeof name) != FILE_IS_MISSING) {
        String_CopySC(new_name->text, name, sizeof name);
        return StoreDevice_NameError(STORE_EXISTS, name, sizeof name);
    }
    if (to != from) {
        take_from(from, file);
        add_to(to, file);
    }
    String_CopyCC(name, sizeof name, StoreDevice_File(file)->name, STORE_NAME_SIZE);
    return 0;
}
