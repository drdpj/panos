/* What the devices do with files. filing_driver.c calls these. */
#include "filing_device.h"

enum {
    OWNER_BITS = 0xF, /* of the attributes */
    PUBLIC_SHIFT = 4, /* from those to the public ones */
    DATED = 0xFFFFFF, /* the high bytes of the load address of a file that has a date */
};

/* ---- Errors ---- */

/* Changes the error of a filing system to one of File's, if it has one that says the same. If not,
   to one of the BBC Micro's. The numbers of File's errors are in its file of messages. */
result_t filing_error(result_t error, const char *name, uint32_t count)
{
    static const struct {
        int32_t filing;
        uint32_t file;
    } errors[] = {
        {FILING_NOT_FOUND, 0x03},    {FILING_BAD_NAME, 0x0B}, {FILING_ALREADY_EXISTS, 0x0E},
        {FILING_OUTSIDE_FILE, 0x12}, {FILING_LOCKED, 0x18},   {FILING_DIRECTORY_NOT_EMPTY, 0x1C},
        {FILING_BAD_RENAME, 0x21},
    };

    if (error >= 0 || error < -0xFF) {
        return error; /* it isn't from a filing system */
    }
    for (uint32_t i = 0; i < sizeof errors / sizeof *errors; i++) {
        if (errors[i].filing == -error) {
            return Error_WithText(FACILITY_FILE, errors[i].file, name, count);
        }
    }
    const char *text = filing_error_text((uint32_t)-error);
    return Error_SetErrorInformation(PANOS_ERROR(FACILITY_BBC, -error), text, String_LengthS(text));
}

/* ---- Information ---- */

/* The high bytes of a load address say whether it holds a date. */
static bool has_date(uint32_t load)
{
    return load >> 8 == DATED;
}

/* On the BBC Micro there are bits for the owner of a file, and the same for everyone else. These
   discs have no owners, so what one can do all can. Acorn: part of 07B8E */
static uint32_t with_public(uint32_t attributes)
{
    return attributes | (attributes & (FILE_READ | FILE_WRITE)) << PUBLIC_SHIFT;
}

static result_t find(const struct filing_place *place, struct file *file)
{
    return place->volume->system->find(place->volume, place->real, file);
}

result_t filing_get_information(const struct filing_place *place,
                                struct driver_information *information)
{
    struct file file;
    result_t result = find(place, &file);

    if (result < 0) {
        return result;
    }
    information->kind = file.is_directory ? FILE_IS_DIRECTORY : FILE_IS_FILE;
    information->length = file.length;
    information->attributes = with_public(file.attributes);
    information->date[0] = has_date(file.load) ? file.execute : 0;
    information->date[1] = has_date(file.load) ? file.load & 0xFF : 0;
    information->load = file.load;
    information->execute = file.execute;
    return 0;
}

/* If a date is given, it goes in the two addresses. */
result_t filing_set_information(const struct filing_place *place,
                                const struct driver_information *information)
{
    struct file file;
    result_t result = find(place, &file);

    if (result < 0) {
        return result;
    }
    file.load = information->load;
    file.execute = information->execute;
    file.attributes = information->attributes & OWNER_BITS;
    if (information->date[0] != 0 || information->date[1] != 0) {
        file.load = (uint32_t)DATED << 8 | (information->date[1] & 0xFF);
        file.execute = information->date[0];
    }
    return place->volume->system->set(place->volume, place->real, &file);
}

/* Makes the record of a file in the heap, and puts it at the start of the list. */
static result_t add_listed(const struct filing_device *device, const struct file *file,
                           address_t *list)
{
    char shown[FILING_NAME_COUNT + 1];
    address_t address;
    bool dated = has_date(file->load);
    struct listed_file listed = {
        .next = *list,
        .is_directory = file->is_directory,
        .load = file->load,
        .execute = file->execute,
        .length = file->length,
        .attributes = with_public(file->attributes),
        .date = {dated ? file->execute : 0, dated ? file->load & 0xFF : 0},
    };

    Storage_Allocate(&address, sizeof listed); /* as File gives it back with Storage */
    if (address == NIL) {
        return PANOS_ERROR(FACILITY_STORE, STORE_FULL);
    }
    filing_name_show(device, file, shown);
    String_CopyCC(shown, sizeof shown, listed.name, sizeof listed.name);
    *(struct listed_file *)AT(address) = listed;
    *list = address;
    return 0;
}

/* Makes a list of the files in a directory. If it fails, the list has what was found before that,
   and File gives it back. */
result_t filing_list(const struct filing_device *device, const struct filing_place *place,
                     address_t *list)
{
    struct file file;
    result_t result = 1;

    *list = NIL;
    for (uint32_t i = 0; result > 0; i++) {
        result = place->volume->system->list(place->volume, place->real, i, &file);
        if (result > 0) {
            result_t added = add_listed(device, &file, list);

            result = added < 0 ? added : result;
        }
    }
    return result;
}

/* ---- Directories for extensions ---- */

/* Gets the directory for an extension, if this file is in one. */
static bool get_extension_directory(const struct filing_device *device, const char *path,
                                    char *directory)
{
    uint32_t start = 0;

    if (!device->extension_directories) {
        return false;
    }
    filing_place_parent(path, directory);
    for (uint32_t i = 0; directory[i] != 0; i++) {
        if (directory[i] == '.') {
            start = i + 1;
        }
    }
    return directory[start] == '_';
}

/* Makes the directory for a file's extension, if it isn't there. */
static result_t prepare(const struct filing_device *device, const struct filing_place *place)
{
    char directory[FILING_REAL_SIZE];

    if (!get_extension_directory(device, place->real, directory)) {
        return 0;
    }
    result_t result = place->volume->system->make_directory(place->volume, directory);
    return result == -FILING_ALREADY_EXISTS ? 0 : result;
}

/* Deletes the directory for a file's extension, if there is nothing left in it. The disc refuses if
   there is something, and that isn't an error. */
static void tidy(const struct filing_device *device, const struct filing_place *place)
{
    char directory[FILING_REAL_SIZE];

    if (get_extension_directory(device, place->real, directory)) {
        (void)place->volume->system->remove(place->volume, directory);
    }
}

/* Loads a whole file. The block says how much room there is, which can be more than the file needs.
 */
result_t filing_load(const struct filing_place *place, const struct driver_block *block)
{
    struct file file;
    result_t result = find(place, &file);

    if (result < 0) {
        return result;
    }
    if (file.length > block->length) {
        return -FILING_OUTSIDE_FILE;
    }
    return place->volume->system->read(place->volume, place->real, 0, file.length,
                                       AT(block->address));
}

/* ---- Changing files ---- */

/* Saves a file with the date now, if the clock is set. One that is replaced keeps its attributes.
 */
result_t filing_save(const struct filing_device *device, const struct filing_place *place,
                     const struct driver_block *block)
{
    struct file file;
    struct time_stamp now;

    if (find(place, &file) < 0) {
        file.attributes = FILE_READ | FILE_WRITE;
    }
    file.is_directory = false;
    file.length = block->length;
    file.load = 0;
    file.execute = 0;
    if (TimeAndDate_BinaryTime(&now) >= 0) {
        file.load = (uint32_t)DATED << 8 | (now.high & 0xFF);
        file.execute = now.low;
    }
    result_t result = prepare(device, place);
    if (result < 0) {
        return result;
    }
    result = place->volume->system->save(place->volume, place->real, &file, AT(block->address));
    if (result < 0) {
        tidy(device, place);
    }
    return result;
}

/* Makes a new file, full of zeros. */
result_t filing_create(const struct filing_device *device, const struct filing_place *place,
                       uint32_t length)
{
    struct file file;
    struct driver_block block = {.length = length};

    if (find(place, &file) >= 0) {
        return -FILING_ALREADY_EXISTS;
    }
    if (length > INT32_MAX - 1) {
        return -FILING_DISC_FULL;
    }
    result_t result = Store_SystemAllocate(&block.address, (int32_t)length + 1);
    if (result < 0) {
        return result;
    }
    bytes_clear(AT(block.address), length);
    result = filing_save(device, place, &block);
    Store_SystemDeallocate(block.address);
    return result;
}

result_t filing_delete(const struct filing_device *device, const struct filing_place *place)
{
    result_t result = place->volume->system->remove(place->volume, place->real);

    if (result >= 0) {
        tidy(device, place);
    }
    return result;
}

/* Both are on the same disc. */
result_t filing_rename(const struct filing_device *device, const struct filing_place *from,
                       const struct filing_place *to)
{
    struct file file;
    result_t result = find(from, &file);

    if (result >= 0) {
        result = prepare(device, to);
    }
    if (result < 0) {
        return result;
    }
    result = from->volume->system->rename(from->volume, from->real, to->real);
    tidy(device, result < 0 ? to : from);
    return result;
}
