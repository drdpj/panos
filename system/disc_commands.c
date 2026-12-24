/* The prompt's commands for files. prompt.c lists them. They use Panos's File, and what is said
   about names in disc/filing_device.h. */
#include "../panos/file.h"
#include "../panos/machine.h"
#include "system.h"
#include "prompt.h"

enum {
    NAME_COUNT = 164, /* the longest name that File makes */
};

/* Shows an error, if this is one. */
static void put_result(result_t result)
{
    if (result < 0) {
        prompt_put_error(result);
    }
}

static uint32_t count_of(const char *s)
{
    return String_LengthS(s) + 1;
}

/* Divides an argument at its first space. Returns false if there is none. */
static bool divide(const char *argument, char *first, uint32_t size, const char **rest)
{
    uint32_t space = 0;

    if (!String_FindS(argument, ' ', &space) || space >= size) {
        prompt_put("What else?\n");
        return false;
    }
    String_CopyCC(argument, space, first, size);
    *rest = argument + space + 1;
    return true;
}

void command_discs(const char *argument)
{
    (void)argument;
    for (int i = 0; i < HARDWARE_MOST_DISCS; i++) {
        const char *kind = discs_kind(i);

        if (kind) {
            prompt_put(kind);
            prompt_put("\n");
        }
    }
}

/* ---- Showing ---- */

/* Shows a file as a row: its name, length, date and attributes. */
static result_t show_file(const char *name, uint32_t count,
                          const struct directory_information *information, uintptr_t argument)
{
    char text[NAME_COUNT + 1];
    char date[24];
    uint32_t length;

    (void)argument;
    String_CopyCC(name, count, text, sizeof text);
    prompt_put(text);
    prompt_put("  ");
    if (information->is_directory) {
        prompt_put("directory");
    } else {
        prompt_put_number(information->file.length, 10);
        if ((information->date.low | information->date.high) != 0 &&
            TimeAndDate_StandardTimeOfBinaryTime(date, sizeof date, &length, &information->date) >=
                0) {
            date[16] = 0; /* the seconds aren't wanted */
            prompt_put(date);
        }
    }
    prompt_put("\n");
    return 0;
}

static result_t show_directory(const char *name)
{
    struct directory_information information;
    char file_name[NAME_COUNT];
    uint32_t length;
    address_t handle;
    result_t count = File_InitDirRead(&handle, name, count_of(name), true, false, "", 1);

    if (count < 0) {
        return count;
    }
    for (uint32_t i = 1; i <= (uint32_t)count; i++) {
        if (File_GetDirEntry(file_name, sizeof file_name, &length, &information, i, handle) >= 0) {
            (void)show_file(file_name, length, &information, 0);
        }
    }
    return File_EndDirRead(handle);
}

/* The argument is empty, or a space and a name or pattern. */
void command_dir(const char *argument)
{
    const char *name = *argument == ' ' ? argument + 1 : argument;

    if (File_IsWild(name, count_of(name))) {
        put_result(File_ExpandWithInfo(name, count_of(name), show_file, 0, false));
    } else {
        put_result(show_directory(name));
    }
}

/* The argument is empty, or a space and a name. Then shows which directory it is. */
void command_choose_directory(const char *argument)
{
    char name[NAME_COUNT + 1];
    uint32_t length;

    if (*argument == ' ') {
        result_t result = File_SetWorkingDirectory(argument + 1, count_of(argument + 1));

        if (result < 0) {
            prompt_put_error(result);
            return;
        }
    }
    result_t result = File_GetWorkingDirectory(name, sizeof name - 1, &length);
    if (result < 0) {
        prompt_put_error(result);
        return;
    }
    name[length] = 0;
    prompt_put(name);
    prompt_put("\n");
}

/* Loads a whole file into the heap. */
static result_t load_file(const char *name, uint32_t count, address_t *address,
                          struct file_information *information, struct time_stamp *date)
{
    result_t result = File_GetFileInformation(information, date, name, count);

    if (result < 0) {
        return result;
    }
    result = Store_SystemAllocate(address, (int32_t)information->length + 1);
    if (result < 0) {
        return result;
    }
    result = File_LoadFile(name, count, information->length, *address);
    if (result < 0) {
        Store_SystemDeallocate(*address);
    }
    return result;
}

void command_show_file(const char *argument)
{
    struct file_information information;
    struct time_stamp date;
    address_t address;
    result_t result = load_file(argument, count_of(argument), &address, &information, &date);

    if (result < 0) {
        prompt_put_error(result);
        return;
    }
    const char *text = AT(address);
    for (uint32_t i = 0; i < information.length; i++) {
        IO_WriteByte((uint8_t)text[i]);
    }
    Store_SystemDeallocate(address);
}

/* ---- Changing ---- */

void command_save(const char *argument)
{
    char name[NAME_COUNT];
    const char *text;

    if (divide(argument, name, sizeof name, &text)) {
        put_result(File_SaveFile(name, sizeof name, String_LengthS(text), ADDRESS_OF(text)));
    }
}

/* Adds a line to the end of a file, through a stream. The end is after all that can be read. */
static result_t append(stream_t stream, const char *text)
{
    uint32_t length;
    uint32_t done;
    result_t result = IO_BytesOutstanding(&length, stream);

    if (result < 0) {
        return result;
    }
    if (length != 0) { /* if not, it may be a device that has no offset */
        result = IO_SetFileOffset(stream, length);
    }
    if (result < 0 && result != PANOS_ERROR(FACILITY_IO, IO_END_OF_FILE)) {
        return result; /* for a stream like this, the end of the file is no error */
    }
    result = IO_SBlockWrite(&done, stream, String_LengthS(text), text);
    return result < 0 ? result : IO_SWriteByte(stream, '\n');
}

void command_append(const char *argument)
{
    char name[NAME_COUNT];
    const char *text;

    if (!divide(argument, name, sizeof name, &text)) {
        return;
    }
    result_t stream = IO_FindUpdate(name, sizeof name);
    if (stream < 0) {
        prompt_put_error(stream);
        return;
    }
    put_result(append((stream_t)stream, text));
    put_result(IO_CloseStream((stream_t)stream));
}

/* Copies a file with its date, to any disc. */
static result_t copy_file(const char *from, uint32_t from_count, const char *to, uint32_t to_count)
{
    struct file_information information;
    struct time_stamp date;
    address_t address;
    result_t result = load_file(from, from_count, &address, &information, &date);

    if (result < 0) {
        return result;
    }
    result = File_SaveFile(to, to_count, information.length, address);
    if (result >= 0) {
        result = File_SetFileInformation(to, to_count, &information, &date);
    }
    Store_SystemDeallocate(address);
    return result;
}

/* The patterns of a copy. */
struct patterns {
    const char *from;
    const char *to;
};

/* Copies one of the files that match a pattern. */
static result_t copy_matching(const char *name, uint32_t count, uintptr_t argument)
{
    const struct patterns *patterns = (const struct patterns *)argument;
    char to[NAME_COUNT];
    uint32_t length;
    result_t result =
        File_FileReplace(to, sizeof to, &length, patterns->from, count_of(patterns->from), name,
                         count, patterns->to, count_of(patterns->to));

    return result < 0 ? result : copy_file(name, count, to, length);
}

void command_copy(const char *argument)
{
    char from[NAME_COUNT];
    const char *to;

    if (!divide(argument, from, sizeof from, &to)) {
        return;
    }
    if (File_IsWild(from, sizeof from)) {
        const struct patterns patterns = {from, to};

        put_result(File_Expand(from, sizeof from, copy_matching, (uintptr_t)&patterns, false));
    } else {
        put_result(copy_file(from, sizeof from, to, count_of(to)));
    }
}

void command_rename(const char *argument)
{
    char from[NAME_COUNT];
    const char *to;

    if (divide(argument, from, sizeof from, &to)) {
        put_result(File_RenameFile(from, sizeof from, to, count_of(to)));
    }
}

void command_delete(const char *argument)
{
    put_result(File_DeleteFile(argument, count_of(argument)));
}

void command_make_directory(const char *argument)
{
    put_result(File_CreateDirectory(argument, count_of(argument)));
}
