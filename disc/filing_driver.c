/* The driver of "adfs:" and "host:": what File can ask for. panos/device.h has the functions. */
#include "filing_device.h"
#include "../panos/file_stream.h"
#include "filing_open.h"

enum {
    TYPE_FILES = 61, /* the flags that Acorn's drivers give for discs */
    TYPE_UNKNOWN = 10,
};

/* The errors of File that aren't those of a filing system. The names are ours. */
enum {
    FILE_NO_DIRECTORY = 0x09,
    FILE_ILLEGAL_NAME = 0x0B,
    FILE_OTHER_DRIVE = 0x0D,
    FILE_ILLEGAL_OPERATION = 0x1F,
    FILE_ALREADY_OPEN = 0x16,
    FILE_IS_A_DIRECTORY = 0x1D,
    FILE_ROOT_RENAMED = 0x20,
    FILE_CURRENT_RENAMED = 0x25,
    FILE_CURRENT_DELETED = 0x26,
};

static result_t error(uint32_t code, const char *name, uint32_t count)
{
    return Error_WithText(FACILITY_FILE, code, name, count);
}

/* Is the current directory this one, or inside it? */
static bool has_current(const struct filing_device *device, const struct filing_place *place)
{
    uint32_t length = String_LengthC(place->path, sizeof place->path);
    char next = device->directory[length];

    return place->drive == device->drive && (next == 0 || next == '.') &&
           String_EqualNoCaseCC(place->path, length, device->directory, length);
}

static bool is_root(const struct filing_place *place)
{
    return place->path[1] == 0;
}

static bool is_directory(const struct filing_place *place)
{
    struct file file;

    return place->volume->system->find(place->volume, place->real, &file) >= 0 && file.is_directory;
}

/* Gives a whole name, such as "adfs::0.$.Src". */
static result_t give_path(uint32_t drive, const char *path, const char *device_name,
                          struct driver_text *text)
{
    const char prefix[] = {':', ':', (char)('0' + drive), '.', 0};
    char whole[FILING_PATH_SIZE + 8];

    String_ConcatCC(device_name, String_LengthS(device_name), prefix, sizeof prefix, whole,
                    sizeof whole);
    String_ConcatCC(whole, sizeof whole, path, FILING_PATH_SIZE, whole, sizeof whole);
    uint32_t length = String_LengthC(whole, sizeof whole);
    if (length > text->count) {
        return PANOS_BUFFER_ERROR(FACILITY_FILE);
    }
    String_CopyCC(whole, sizeof whole, text->text, text->count);
    text->count = length;
    return 0;
}

static const char *device_name(const struct filing_device *device)
{
    return device->extension_directories ? "adfs" : "host";
}

/* ---- The functions ---- */

static void describe(const struct filing_device *device, struct device_type *type)
{
    const struct device_type files = {
        .flags = TYPE_FILES,
        .unknown = TYPE_UNKNOWN,
        .rest = {device->extension_directories},
    };

    *type = files;
}

static result_t set_directory(struct filing_device *device, const struct filing_place *place,
                              const char *data, uint32_t count)
{
    if (!is_directory(place)) {
        return error(FILE_NO_DIRECTORY, data, count);
    }
    device->drive = place->drive;
    String_CopyCC(place->path, sizeof place->path, device->directory, sizeof device->directory);
    return 0;
}

static result_t delete(const struct filing_device *device, const struct filing_place *place)
{
    if (has_current(device, place)) {
        return error(FILE_CURRENT_DELETED, "", 1);
    }
    return filing_delete(device, place);
}

/* A directory's name can't have an extension. */
static result_t rename(const struct filing_device *device, const struct filing_place *from,
                       const struct driver_text *new_name)
{
    struct filing_place to;
    uint32_t dash = 0;
    result_t result = filing_place_find(device, new_name->text, new_name->count, &to);

    if (result < 0) {
        return result;
    }
    if (to.drive != from->drive) {
        return error(FILE_OTHER_DRIVE, "", 1);
    }
    if (is_root(from) || is_root(&to)) {
        return error(FILE_ROOT_RENAMED, "", 1);
    }
    if (has_current(device, from)) {
        return error(FILE_CURRENT_RENAMED, "", 1);
    }
    if (String_FindC(new_name->text, new_name->count, '-', &dash) && is_directory(from)) {
        return error(FILE_ILLEGAL_NAME, new_name->text, new_name->count);
    }
    return filing_rename(device, from, &to);
}

/* Opens a file, and makes a stream for it. For output it is a new file, in place of any that was
   there. */
static result_t open_stream(const struct filing_device *device, const struct filing_place *place,
                            const struct find *find)
{
    const struct driver_block nothing = {0, 0};
    bool writes = find->mode != MODE_INPUT;
    result_t result = 0;

    if (is_directory(place)) {
        return error(FILE_IS_A_DIRECTORY, place->path, sizeof place->path);
    }
    if (find->mode == MODE_OUTPUT) {
        result = filing_save(device, place, &nothing);
    } else {
        struct file file;

        result = place->volume->system->find(place->volume, place->real, &file);
        if (result >= 0 && writes && (file.attributes & FILE_LOCKED) != 0) {
            result = -FILING_LOCKED;
        }
    }
    if (result >= 0) {
        result = filing_open(place->volume, place->real, writes);
    }
    return result < 0 ? result : File_OpenStream(AT(find->stream), find->mode, (uint32_t)result);
}

/* Would this function change a file that is open? */
static bool is_in_use(const struct filing_place *place, uint32_t function, const void *parameter)
{
    const struct find *find = parameter;

    switch (function) {
    case DRIVER_SAVE:
    case DRIVER_DELETE:
    case DRIVER_RENAME:
        return filing_is_open(place->volume, place->real);
    case DRIVER_FIND:
        return find->mode == MODE_OUTPUT && filing_is_open(place->volume, place->real);
    default:
        return false;
    }
}

/* Does one of the functions that need to know where a name leads. */
static result_t call_at_place(struct filing_device *device, uint32_t function, const char *data,
                              uint32_t count, void *parameter)
{
    struct filing_place place;
    result_t result = filing_place_find(device, data, count, &place);

    if (result < 0) {
        return result;
    }
    if (is_in_use(&place, function, parameter)) {
        return error(FILE_ALREADY_OPEN, data, count);
    }
    switch (function) {
    case DRIVER_FIND:
        return open_stream(device, &place, parameter);
    case DRIVER_LOAD:
        return filing_load(&place, parameter);
    case DRIVER_SAVE:
        return filing_save(device, &place, parameter);
    case DRIVER_CREATE_FILE:
        return filing_create(device, &place, *(const uint32_t *)parameter);
    case DRIVER_CREATE_DIRECTORY:
        return place.volume->system->make_directory(place.volume, place.real);
    case DRIVER_DELETE:
        return delete(device, &place);
    case DRIVER_RENAME:
        return rename(device, &place, parameter);
    case DRIVER_GET_INFORMATION:
        return filing_get_information(&place, parameter);
    case DRIVER_SET_INFORMATION:
        return filing_set_information(&place, parameter);
    case DRIVER_SET_DIRECTORY:
        return set_directory(device, &place, data, count);
    case DRIVER_LIST:
        return filing_list(device, &place, parameter);
    case DRIVER_FULL_NAME:
        return give_path(place.drive, place.path, device_name(device), parameter);
    default:
        return error(FILE_ILLEGAL_OPERATION, data, count);
    }
}

/* "data" is the name of a file, without its device. */
result_t filing_driver(struct filing_device *device, uint32_t function, const char *data,
                       uint32_t data_count, void *parameter)
{
    switch (function) {
    case DRIVER_ADDED:
    case DRIVER_REMOVED:
        return 0;
    case DRIVER_TYPE:
        describe(device, parameter);
        return 0;
    case DRIVER_GET_DIRECTORY:
        return give_path(device->drive, device->directory, device_name(device), parameter);
    default:
        return filing_error(call_at_place(device, function, data, data_count, parameter), data,
                            data_count);
    }
}
