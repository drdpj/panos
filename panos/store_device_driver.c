/* The driver of the device "store:": what File can ask for. From Panos 1.40, module 48 (158A4).
   device.h has the functions, and the parameter of each.

   DIFFERENT: an address of FFFF0000 or more was in the BBC Micro. There is none here. */
#include "machine.h"
#include "store_device_private.h"

enum {
    TYPE_FILES = 61,
    TYPE_UNKNOWN = 15,
};

/* ---- The device ---- */

/* Makes the root, which is empty. Then nothing is open. */
static result_t start(void)
{
    address_t address = StoreDevice_NewDirectory();
    struct store_file *root = StoreDevice_File(address);

    String_CopyCC("$", 2, store_device.current_path, STORE_PATH_SIZE);
    String_CopyCC("$", 2, root->name, sizeof root->name);
    root->magic = STORE_DIRECTORY_USED;
    root->attributes = STORE_IS_ROOT;
    root->date.low = 0;
    root->date.high = 0;
    root->length = 0;
    root->next = NIL;
    root->contents = address;
    root->data = NIL;
    store_device.root = address;
    store_device.current = address;
    for (uint32_t i = 0; i < STORE_MOST_OPEN; i++) {
        store_device.open[i].in_use = false;
    }
    return 0;
}

/* Puts a text, and a zero byte, where the driver was told to. */
static void give(const char *text, struct driver_text *to)
{
    uint32_t length = String_LengthC(text, STORE_PATH_SIZE);

    for (uint32_t i = 0; i < length; i++) {
        to->text[i] = text[i];
    }
    to->text[length] = 0;
    to->count = length;
}

static void give_directory(const char *name, uint32_t count, struct driver_text *to)
{
    char whole[STORE_PATH_SIZE];

    String_ConcatCC(":", 1, store_device.current_path, STORE_PATH_SIZE, whole, sizeof whole);
    String_ConcatCC(name, count, whole, sizeof whole, whole, sizeof whole);
    give(whole, to);
}

static result_t set_directory(const char *path)
{
    address_t outside;
    address_t file;
    result_t kind = StoreDevice_Find(&outside, &file, path, STORE_PATH_SIZE);

    if (kind < 0) {
        return kind;
    }
    if (kind != FILE_IS_DIRECTORY) {
        return StoreDevice_NameError(kind == FILE_IS_FILE ? STORE_NOT_A_DIRECTORY
                                                          : STORE_NO_DIRECTORY,
                                     path, STORE_PATH_SIZE);
    }
    store_device.current = file;
    String_CopyCC(path, STORE_PATH_SIZE, store_device.current_path, STORE_PATH_SIZE);
    return kind;
}

static result_t describe(struct device_type *type)
{
    const struct device_type files = {.flags = TYPE_FILES, .unknown = TYPE_UNKNOWN};

    *type = files;
    return 0;
}

/* ---- Whole files ---- */

/* Opens a file and makes a stream for it. */
static result_t open_stream(const char *path, const struct find *find)
{
    result_t number = StoreDevice_Open(find->mode, -1, path);

    if (number >= 0) {
        struct stream *stream = AT(find->stream);

        stream->procedure = ADDRESS_OF(StoreDevice_Stream);
        stream->mode = find->mode;
        stream->status = 0;
        stream->file = (uint32_t)number;
    }
    return number;
}

/* DIFFERENT: if the file is being written, the original copies all the store that it has, and so
   more than there may be room for. */
static result_t load(const char *path, const struct driver_block *block)
{
    result_t number = StoreDevice_Open(MODE_INPUT, 0, path);

    if (number < 0) {
        return number;
    }
    struct open_store_file *open = StoreDevice_OpenFile((uint32_t)number);
    open->in_use = false;
    if (open->length > block->length) {
        return StoreDevice_NameError(STORE_TOO_LARGE, path, STORE_PATH_SIZE);
    }
    uint8_t *to = AT(block->address);
    address_t address = StoreDevice_File(open->file)->data;
    uint32_t left = open->length;
    while (address != NIL && left != 0) {
        const struct extent *extent = AT(address);
        const uint8_t *from = AT(extent->data);

        for (uint32_t i = 0; i <= extent->high && left != 0; i++) {
            *to = from[i];
            to++;
            left--;
        }
        address = extent->next;
    }
    return number;
}

static result_t save(const char *path, const struct driver_block *block)
{
    result_t number = StoreDevice_Open(MODE_OUTPUT, (int32_t)block->length, path);

    if (number < 0) {
        return number;
    }
    struct open_store_file *open = StoreDevice_OpenFile((uint32_t)number);
    if (block->length != 0) {
        const struct extent *extent = AT(StoreDevice_File(open->file)->data);
        const uint8_t *from = AT(block->address);
        uint8_t *to = AT(extent->data);

        for (uint32_t i = 0; i < block->length; i++) {
            to[i] = from[i];
        }
    }
    open->length = block->length;
    StoreDevice_Close(open);
    return number;
}

/* Makes a file of a length. What is in it can be anything. */
static result_t create(char *path, uint32_t length)
{
    address_t directory;
    result_t result = StoreDevice_FindDirectory(&directory, path, STORE_PATH_SIZE);

    if (result < 0) {
        return result;
    }
    result = StoreDevice_Create(directory, path, STORE_PATH_SIZE, (int32_t)length);
    if (result >= 0) {
        struct open_store_file *open = StoreDevice_OpenFile((uint32_t)result);

        open->mode = MODE_OUTPUT;
        open->length = length;
        StoreDevice_Close(open);
    }
    return result;
}

static result_t delete(char *path)
{
    address_t directory;
    result_t result = StoreDevice_FindDirectory(&directory, path, STORE_PATH_SIZE);

    return result < 0 ? result : StoreDevice_Delete(directory, path, STORE_PATH_SIZE);
}

/* Gives where a file is in the store, if it is all in one piece. */
static result_t give_address(const char *path, struct driver_block *block)
{
    address_t outside;
    address_t address;
    result_t kind = StoreDevice_Find(&outside, &address, path, STORE_PATH_SIZE);

    if (kind < 0) {
        return kind;
    }
    if (kind != FILE_IS_FILE) {
        return StoreDevice_NameError(kind == FILE_IS_MISSING ? STORE_NOT_FOUND : STORE_NOT_A_FILE,
                                     path, STORE_PATH_SIZE);
    }
    const struct store_file *file = StoreDevice_File(address);
    const struct extent *extent = AT(file->data);
    if (file->data == NIL || extent->next != NIL) {
        return StoreDevice_NameError(STORE_IN_PIECES, path, STORE_PATH_SIZE);
    }
    block->address = extent->data;
    block->length = file->length;
    return kind;
}

/* ---- The driver ---- */

/* Those that don't need a path. Returns false if this isn't one. */
static bool do_device(uint32_t function, const char *name, uint32_t count, void *parameter,
                      result_t *result)
{
    *result = 0;
    switch (function) {
    case DRIVER_ADDED:
        *result = start();
        return true;
    case DRIVER_TYPE:
        *result = describe(parameter);
        return true;
    case DRIVER_GET_DIRECTORY:
        give_directory(name, count, parameter);
        return true;
    case DRIVER_REMOVED:
    case DRIVER_LOG_ON:
    case DRIVER_LOG_OFF:
        return true;
    default:
        return false;
    }
}

/* Those that do. */
static result_t do_path(uint32_t function, char *path, void *parameter)
{
    switch (function) {
    case DRIVER_FIND:
        return open_stream(path, parameter);
    case DRIVER_LOAD:
        return load(path, parameter);
    case DRIVER_SAVE:
        return save(path, parameter);
    case DRIVER_CREATE_FILE:
        return create(path, *(const uint32_t *)parameter);
    case DRIVER_CREATE_DIRECTORY:
        return StoreDevice_CreateDirectory(path);
    case DRIVER_DELETE:
        return delete(path);
    case DRIVER_RENAME:
        return StoreDevice_Rename(path, parameter);
    case DRIVER_GET_INFORMATION:
        return StoreDevice_GetInformation(path, parameter);
    case DRIVER_SET_INFORMATION:
        return StoreDevice_SetInformation(path, parameter);
    case DRIVER_SET_DIRECTORY:
        return set_directory(path);
    case DRIVER_LIST:
        return StoreDevice_List(path, parameter);
    case DRIVER_FILE_ADDRESS:
        return give_address(path, parameter);
    default:
        give(path, parameter); /* DRIVER_FULL_NAME. Not every driver gives the device */
        return 0;
    }
}

/* Acorn: 158A4 */
result_t StoreDevice_Driver(uint32_t function, const char *name, uint32_t name_count,
                            const char *data, uint32_t data_count, void *parameter)
{
    char path[STORE_PATH_SIZE];
    uint32_t number = 0;
    result_t result;

    if (String_FindC(name, name_count, '#', &number)) {
        return StoreDevice_NameError(STORE_BAD_DEVICE, name, name_count);
    }
    if (function == DRIVER_ADDED || function == DRIVER_TYPE || function >= DRIVER_LOG_ON) {
        return do_device(function, name, name_count, parameter, &result)
                   ? result
                   : Device_Error(IO_WRONG_OPERATION);
    }
    result = StoreDevice_WholePath(data, data_count, path);
    if (result < 0) {
        return result;
    }
    String_CopyCC(path, sizeof path, store_device.last_path, sizeof store_device.last_path);
    if (do_device(function, name, name_count, parameter, &result)) {
        return result;
    }
    return do_path(function, path, parameter);
}
