/* The device "store:": what is known about its files, and lists of them. From Panos 1.40, module 48
   (parts of 158A4). */
#include "machine.h"
#include "store_device_private.h"

enum {
    BYTE = 0xFF,
};

result_t StoreDevice_GetInformation(const char *path, struct driver_information *information)
{
    address_t outside;
    address_t address;
    result_t kind = StoreDevice_Find(&outside, &address, path, STORE_PATH_SIZE);

    if (kind < 0) {
        return kind;
    }
    information->kind = (uint32_t)kind;
    if (kind == FILE_IS_MISSING) {
        return StoreDevice_NameError(STORE_OBJECT_NOT_FOUND, path, STORE_PATH_SIZE);
    }
    const struct store_file *file = StoreDevice_File(address);
    information->length = file->length;
    information->date[0] = file->date.low;
    information->date[1] = file->date.high;
    information->attributes = file->attributes ^ STORE_NOT_LOCKED;
    information->load = file->load;
    information->execute = file->execute;
    return kind;
}

/* The root stays locked. */
result_t StoreDevice_SetInformation(const char *path, const struct driver_information *information)
{
    address_t outside;
    address_t address;
    result_t kind = StoreDevice_Find(&outside, &address, path, STORE_PATH_SIZE);

    if (kind < 0) {
        return kind;
    }
    if (kind == FILE_IS_MISSING) {
        return StoreDevice_NameError(STORE_OBJECT_NOT_FOUND, path, STORE_PATH_SIZE);
    }
    struct store_file *file = StoreDevice_File(address);
    uint32_t root = file->attributes & STORE_IS_ROOT;
    uint32_t attributes = (information->attributes & BYTE) ^ STORE_NOT_LOCKED;
    file->date.low = information->date[0];
    file->date.high = information->date[1];
    file->load = information->load;
    file->execute = information->execute;
    file->attributes = root | (root != 0 ? attributes & ~(uint32_t)STORE_NOT_LOCKED : attributes);
    return kind;
}

/* Makes the record of a file that File wants for a list. */
static result_t add_listed(const struct store_file *file, address_t *files)
{
    address_t address;

    if (Store_SystemAllocate(&address, sizeof(struct listed_file)) < 0) {
        return StoreDevice_Error(STORE_NO_ROOM);
    }
    struct listed_file *listed = AT(address);
    listed->next = *files;
    String_CopyCC(file->name, sizeof file->name, listed->name, sizeof listed->name);
    listed->is_directory = file->contents != NIL;
    listed->date[0] = file->date.low;
    listed->date[1] = file->date.high;
    listed->load = file->load;
    listed->execute = file->execute;
    listed->length = file->length;
    listed->attributes = file->attributes ^ STORE_NOT_LOCKED;
    *files = address;
    return 0;
}

/* Lists a directory, up to the root, which comes after its last file. */
result_t StoreDevice_List(const char *path, address_t *files)
{
    address_t outside;
    address_t address;
    result_t result = StoreDevice_Find(&outside, &address, path, STORE_PATH_SIZE);

    if (result < 0) {
        return result;
    }
    if (result != FILE_IS_DIRECTORY) {
        return StoreDevice_NameError(STORE_NOT_A_DIRECTORY, path, STORE_PATH_SIZE);
    }
    address = StoreDevice_File(address)->contents;
    while (result >= 0 && address != store_device.root) {
        result = add_listed(StoreDevice_File(address), files);
        address = StoreDevice_File(address)->next;
    }
    return result;
}
