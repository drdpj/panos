/* A device with files that never change, for testing File. It records what it is asked to do.
   file_original.py has the same.

   A name that begins with 'f' is for a device that keeps names as they are. Any other keeps
   "Hello-mod" as "_mod.Hello". If a path has a '!', then the character after it says which function
   fails: 'a' for 0, 'b' for 1 and so on. */
#include "calls.h"

enum {
    TEST_ERROR = 99,
    NOT_FOUND = 3,
};

/* A file. The path is as the disc has it. */
struct tree_file {
    const char *path;
    uint32_t kind;
    uint32_t load;
    uint32_t execute;
    uint32_t length;
    uint32_t attributes;
    uint32_t date[2];
};

#include "file_tree.h"

enum {
    TREE_COUNT = sizeof tree / sizeof *tree,
    MOST_NEW_FILES = 48,
};

static bool in_use;
static struct tree_file new_files[MOST_NEW_FILES]; /* that a session has added */
static uint32_t new_count;

void calls_forget_tree(void)
{
    in_use = false;
    new_count = 0;
    handler_event_waiting = 0;
    handler_event_error = 0;
    file_has_other_names = false;
}

static void add_file(const struct call *call)
{
    const struct tree_file file = {call->text, call->arguments[0], 1, 2, 3, 4, {5, 6}};

    new_files[new_count] = file;
    new_count++;
}

/* Puts the files in use, or sets the event that is waiting. Returns false if the recording isn't
 * about this. */
bool calls_set_tree(const struct call *call)
{
    switch (call->procedure) {
    case P_TREE:
        in_use = true;
        return true;
    case P_NEW_FILE:
        add_file(call);
        return true;
    case P_EVENT:
        handler_event_waiting = call->arguments[0];
        handler_event_error = (result_t)call->arguments[1];
        return true;
    default:
        return false;
    }
}

bool calls_has_tree(void)
{
    return in_use;
}

/* Returns null if there is no such file. */
static const struct tree_file *find_file(const char *path)
{
    for (uint32_t i = 0; i < TREE_COUNT + new_count; i++) {
        const struct tree_file *file = i < TREE_COUNT ? &tree[i] : &new_files[i - TREE_COUNT];

        if (String_EqualNoCaseCC(file->path, String_LengthS(file->path), path,
                                 CALLS_LONGEST_PATH)) {
            return file;
        }
    }
    return 0;
}

/* Is a file in this directory itself? */
static bool is_inside(const struct tree_file *file, const char *path)
{
    uint32_t start = calls_last_part(file->path);
    char parent[CALLS_LONGEST_PATH];

    if (start == 0) {
        return false;
    }
    String_ExtractCC(file->path, String_LengthS(file->path), 0, start - 1, parent, sizeof parent);
    return String_EqualNoCaseCC(parent, sizeof parent, path, CALLS_LONGEST_PATH);
}

/* ---- The functions ---- */

static void record_text(const char *text, uint32_t count)
{
    uint32_t length = String_LengthC(text, count);

    for (uint32_t i = 0; i < length; i++) {
        calls_write((uint8_t)text[i]);
    }
    calls_write('|');
}

static void record_words(const uint32_t *words, uint32_t count)
{
    for (uint32_t i = 0; i < 4 * count; i++) {
        calls_write((uint8_t)(words[i / 4] >> (8 * (i % 4))));
    }
}

static void record_parameter(uint32_t function, const void *parameter)
{
    const struct driver_text *text = parameter;
    const struct driver_information *information = parameter;

    switch (function) {
    case DRIVER_LOAD:
    case DRIVER_SAVE:
        record_words(parameter, 2);
        break;
    case DRIVER_CREATE_FILE:
    case DRIVER_CREATE_DIRECTORY:
        record_words(parameter, 1);
        break;
    case DRIVER_RENAME:
        record_text(text->text, text->count);
        break;
    case DRIVER_SET_INFORMATION:
        record_words(&information->length, 6);
        break;
    default:
        break;
    }
}

static result_t get_information(const char *path, struct driver_information *information)
{
    const struct tree_file *file = find_file(path);

    if (!file) {
        return PANOS_ERROR(FACILITY_FILE, NOT_FOUND);
    }
    information->kind = file->kind;
    information->length = file->length;
    information->attributes = file->attributes;
    information->date[0] = file->date[0];
    information->date[1] = file->date[1];
    information->load = file->load;
    information->execute = file->execute;
    return 0;
}

/* Puts each file at the start of the list, as the ADFS driver of 1.4 does. */
static result_t list_files(const char *path, address_t *list)
{
    const struct tree_file *directory = find_file(path);

    if (!directory || directory->kind != FILE_IS_DIRECTORY) {
        return PANOS_ERROR(FACILITY_FILE, NOT_FOUND);
    }
    *list = NIL;
    for (uint32_t i = 0; i < TREE_COUNT; i++) {
        const struct tree_file *file = &tree[i];

        if (is_inside(file, path)) {
            address_t address;

            Storage_Allocate(&address, sizeof(struct listed_file));
            if (address == NIL) {
                return PANOS_ERROR(FACILITY_IO, IO_NO_ROOM);
            }
            struct listed_file *listed = AT(address);
            const struct listed_file empty = {.next = *list};
            *listed = empty;
            String_CopySC(file->path + calls_last_part(file->path), listed->name,
                          sizeof listed->name);
            listed->is_directory = file->kind == FILE_IS_DIRECTORY;
            listed->load = file->load;
            listed->execute = file->execute;
            listed->length = file->length;
            listed->attributes = file->attributes;
            listed->date[0] = file->date[0];
            listed->date[1] = file->date[1];
            *list = address;
        }
    }
    return 0;
}

static void set_type(const char *name, struct device_type *type)
{
    const struct device_type files = {
        .flags = 61,
        .rest = {name[0] != 'f' && name[0] != 'F'},
    };

    *type = files;
}

static void give_text(const char *text, struct driver_text *given)
{
    uint32_t length = String_LengthC(text, CALLS_LONGEST_PATH);

    for (uint32_t i = 0; i <= length && i < given->count; i++) {
        given->text[i] = text[i];
    }
    given->count = length;
}

static void give_full_name(const char *name, uint32_t count, const char *path,
                           struct driver_text *given)
{
    char whole[CALLS_LONGEST_PATH];

    if (name[0] == 'f' || name[0] == 'F') {
        give_text(path, given);
        return;
    }
    String_ConcatCC(name, count, ":", 1, whole, sizeof whole);
    String_ConcatCC(whole, sizeof whole, path, CALLS_LONGEST_PATH, whole, sizeof whole);
    give_text(whole, given);
}

static void give_address(struct driver_block *block)
{
    block->address = 0x12345;
    block->length = 77;
}

/* Does the path say that this function fails? */
static bool must_fail(uint32_t function, const char *path, uint32_t count)
{
    uint32_t mark = 0;

    return String_FindC(path, count, '!', &mark) && mark + 1 < count &&
           (uint8_t)path[mark + 1] == 'a' + function;
}

result_t calls_tree_driver(uint32_t function, const char *name, uint32_t name_count,
                           const char *data, uint32_t data_count, void *parameter)
{
    static const char working[CALLS_LONGEST_PATH] = "test:$.work";
    char path[CALLS_LONGEST_PATH];
    result_t result;

    calls_write('D');
    calls_write((uint8_t)function);
    record_text(name, name_count);
    record_text(data, data_count);
    record_parameter(function, parameter);
    if (must_fail(function, data, data_count)) {
        return PANOS_ERROR(FACILITY_IO, TEST_ERROR);
    }
    if (calls_image_driver(function, parameter, &result)) {
        return result;
    }
    calls_whole_path(name, data, data_count, path);
    switch (function) {
    case DRIVER_FIND: {
        const struct find *find = parameter;

        if (!calls_choose_file(path)) {
            return PANOS_ERROR(FACILITY_FILE, NOT_FOUND);
        }
        return File_OpenStream(AT(find->stream), find->mode, CALLS_FILE);
    }
    case DRIVER_GET_INFORMATION:
        return get_information(path, parameter);
    case DRIVER_LIST:
        return list_files(path, parameter);
    case DRIVER_TYPE:
        set_type(name, parameter);
        return 0;
    case DRIVER_FULL_NAME:
        give_full_name(name, name_count, path, parameter);
        return 0;
    case DRIVER_GET_DIRECTORY:
        give_text(working, parameter);
        return 0;
    case DRIVER_FILE_ADDRESS:
        give_address(parameter);
        return 0;
    default:
        return (result_t)function;
    }
}
