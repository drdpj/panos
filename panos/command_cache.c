/* Command: the built-in command ".cache", which puts files in the device "store:", so that they are
   found faster. From Panos 1.40, module 39 (12017 to 122AD). */
#include "command_private.h"
#include "decode_arg.h"
#include "program.h"

enum {
    MOST_FILES = 4,
    SOURCE_COUNT = 80,
    CACHE_NAME_COUNT = 64,
    ACCESS_BITS = 15, /* the attributes that say what can be done with a file */
    ALL_ACCESS = 7,   /* all of that but being locked, which stops it being deleted */
};

/* The files to put together. */
struct sources {
    uint32_t count;
    uint32_t length; /* of them all */
    char names[MOST_FILES][SOURCE_COUNT + 1];
    struct directory_information information[MOST_FILES];
};

/* ---- Arguments ---- */

static void get_sources(struct sources *sources, address_t arguments)
{
    uint32_t length;

    Command_Check(DecodeArg_GetNumberOfValues(&sources->count, "FILE", 4, arguments));
    for (uint32_t i = 0; Command_Ok() && (i == 0 || i < sources->count); i++) {
        Command_Check(DecodeArg_GetFileArg(sources->names[i], SOURCE_COUNT, &length,
                                           &sources->information[i], "file", 4, i + 1, arguments));
        if (Command_Ok()) {
            sources->names[i][SOURCE_COUNT] = 0;
            sources->length += sources->information[i].file.length;
        }
    }
}

/* Gets the name for the new file: the argument "as", or else the last part of the first file's
   name. */
static void get_name(char *name, const struct sources *sources, address_t arguments)
{
    const char *source = sources->names[0];
    uint32_t number = 0;
    uint32_t length;

    Command_Check(DecodeArg_GetNumberOfValues(&number, "as", 2, arguments));
    if (!Command_Ok()) {
        return;
    }
    if (number != 0) {
        Command_Check(
            DecodeArg_GetStringArg(name, CACHE_NAME_COUNT, &length, "as", 2, 1, arguments));
    } else {
        length = String_LengthC(source, SOURCE_COUNT);
        uint32_t start = length;
        while (start > 0 && source[start - 1] != '.' && source[start - 1] != ':') {
            start--;
        }
        String_ExtractCC(source, SOURCE_COUNT, start, length, name, CACHE_NAME_COUNT);
    }
    if (Command_Ok()) {
        String_ConcatCC("Store:", 6, name, CACHE_NAME_COUNT, name, CACHE_NAME_COUNT);
    }
}

/* ---- Files ---- */

/* Deletes the file that was there, even if it is locked. */
static void remove_old(const char *name)
{
    struct file_information information;
    struct time_stamp date;

    if (File_GetFileInformation(&information, &date, name, CACHE_NAME_COUNT) < FILE_IS_FILE) {
        return;
    }
    information.attributes = (information.attributes & ~(uint32_t)ACCESS_BITS) | ALL_ACCESS;
    (void)File_SetFileInformation(name, CACHE_NAME_COUNT, &information, &date);
    Command_Check(File_DeleteFile(name, CACHE_NAME_COUNT));
}

/* Loads the files one after another to where the new one is in the store. */
static void load(const struct sources *sources, const char *name)
{
    address_t address = 0;
    uint32_t room = 0;

    Command_Check(File_StoreFileAddress(&address, &room, name, CACHE_NAME_COUNT));
    for (uint32_t i = 0; i < sources->count && Command_Ok(); i++) {
        uint32_t length = sources->information[i].file.length;

        Command_Check(File_LoadFile(sources->names[i], SOURCE_COUNT, room, address));
        room -= length;
        address += length;
    }
}

/* Makes the new file. It has the addresses, attributes and date of the first one. If something goes
   wrong after it is made, it is deleted. */
static void make(const struct sources *sources, const char *name)
{
    const struct directory_information *first = &sources->information[0];

    Command_Check(File_CreateFile(name, CACHE_NAME_COUNT, sources->length));
    if (!Command_Ok()) {
        return;
    }
    Command_Check(File_SetFileInformation(name, CACHE_NAME_COUNT, &first->file, &first->date));
    if (Command_Ok()) {
        load(sources, name);
    }
    if (!Command_Ok()) {
        (void)File_DeleteFile(name, CACHE_NAME_COUNT);
    }
}

/* ---- The command ---- */

/* Acorn: 12017 */
void Command_Cache(const char *arguments, uint32_t count)
{
    static const char keys[] = "FILE/E/4 As/1 Force/S";
    struct sources sources = {0};
    char name[CACHE_NAME_COUNT];
    address_t decoded = NIL;

    Command_Check(DecodeArg_DecodeInit(&decoded, keys, sizeof keys - 1, arguments, count));
    if (!Command_Ok()) {
        return;
    }
    get_sources(&sources, decoded);
    if (Command_Ok()) {
        get_name(name, &sources, decoded);
    }
    if (Command_Ok() && Program_SwitchRequired("Force", 5, decoded, 0) != 0) {
        remove_old(name);
    }
    if (Command_Ok()) {
        make(&sources, name);
    }
    Command_Check(DecodeArg_DecodeEnd(decoded));
}
