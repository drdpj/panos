/* Uses Panos's File on a disc image, through the devices in disc/, for device_test.py. It is an
   ordinary program. usage: file_tool IMAGE

   It reads commands, one on each line, with a tab between the parts. After each it writes the
   result, in hexadecimal. The names are Panos's, such as "$.Src.Hello-mod".
     cd NAME    pwd    save NAME TEXT    load NAME    create NAME LENGTH    mkdir NAME
     lock NAME    delete NAME    rename NAME NAME    info NAME    list NAME EXTENSION    expand
   PATTERN Those for streams are in stream_commands.c. */
#include "../../disc/adfs.h"
#include "../../disc/fat.h"
#include "../../disc/filing_device.h"
#include "../../panos/machine.h"
#include "file_tool.h"
#include "image.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    MOST_PARTS = 4,
    HEAP_START = 64 * 1024,
    MODULES_START = 60 * 1024,
    NAME_COUNT = 164,
};

/* ---- Commands ---- */

static uint32_t count_of(const char *s)
{
    return (uint32_t)strlen(s) + 1;
}

static result_t show_directory(char **part)
{
    struct directory_information information;
    address_t handle;
    char name[NAME_COUNT];
    uint32_t length;
    result_t count = File_InitDirRead(&handle, part[1], count_of(part[1]), true, false, part[2],
                                      count_of(part[2]));

    if (count < 0) {
        return count;
    }
    for (uint32_t i = 1; i <= (uint32_t)count; i++) {
        result_t result = File_GetDirEntry(name, sizeof name, &length, &information, i, handle);

        if (result < 0) {
            return result;
        }
        printf("%.*s\t%x\t%x\n", (int)length, name, information.is_directory,
               information.file.length);
    }
    return File_EndDirRead(handle);
}

static result_t load(const char *name)
{
    uint32_t *text = (uint32_t *)(void *)(Machine_Base + 1024); /* before the heap */
    struct file_information information;
    struct time_stamp date;
    result_t result = File_GetFileInformation(&information, &date, name, count_of(name));

    if (result >= 0) {
        /* The size is how much room there is. Too little is an error, and too much is not. */
        if (information.length != 0 &&
            File_LoadFile(name, count_of(name), information.length - 1, ADDRESS_OF(text)) >= 0) {
            puts("loaded into too little room");
        }
        result = File_LoadFile(name, count_of(name), information.length + 100, ADDRESS_OF(text));
    }
    if (result >= 0) {
        (void)fwrite(text, 1, information.length, stdout);
        printf("\n");
    }
    return result;
}

static result_t show_information(const char *name)
{
    struct file_information information;
    struct time_stamp date;
    result_t result = File_GetFileInformation(&information, &date, name, count_of(name));

    if (result >= 0) {
        printf("%x\t%x\t%x\n", information.length, date.low, date.high);
    }
    return result;
}

static result_t lock(const char *name)
{
    struct file_information information;
    struct time_stamp date;
    result_t result = File_GetFileInformation(&information, &date, name, count_of(name));

    if (result < 0) {
        return result;
    }
    information.attributes |= FILE_LOCKED;
    return File_SetFileInformation(name, count_of(name), &information, &date);
}

static result_t show_working_directory(void)
{
    char name[NAME_COUNT + 1] = "";
    uint32_t length;
    result_t result = File_GetWorkingDirectory(name, NAME_COUNT, &length);

    printf("%s\n", name);
    return result;
}

static result_t show_name(const char *name, uint32_t count, uintptr_t argument)
{
    (void)argument;
    printf("%.*s\n", (int)count, name);
    return 0;
}

static result_t save(const char *name, const char *text)
{
    char *copy = (char *)Machine_Base + 1024;

    (void)strcpy(copy, text); /* NOLINT(clang-analyzer-security.insecureAPI.strcpy): it fits */
    return File_SaveFile(name, count_of(name), count_of(text) - 1, ADDRESS_OF(copy));
}

/* ---- Lines ---- */

static result_t obey(char **part)
{
    const char *command = part[0];
    const char *name = part[1];
    uint32_t count = count_of(name);

    if (strcmp(command, "cd") == 0) {
        return File_SetWorkingDirectory(name, count);
    }
    if (strcmp(command, "pwd") == 0) {
        return show_working_directory();
    }
    if (strcmp(command, "save") == 0) {
        return save(name, part[2]);
    }
    if (strcmp(command, "load") == 0) {
        return load(name);
    }
    if (strcmp(command, "create") == 0) {
        return File_CreateFile(name, count, (uint32_t)strtoul(part[2], 0, 16));
    }
    if (strcmp(command, "mkdir") == 0) {
        return File_CreateDirectory(name, count);
    }
    if (strcmp(command, "delete") == 0) {
        return File_DeleteFile(name, count);
    }
    if (strcmp(command, "rename") == 0) {
        return File_RenameFile(name, count, part[2], count_of(part[2]));
    }
    if (strcmp(command, "lock") == 0) {
        return lock(name);
    }
    if (strcmp(command, "info") == 0) {
        return show_information(name);
    }
    if (strcmp(command, "list") == 0) {
        return show_directory(part);
    }
    if (strcmp(command, "expand") == 0) {
        return File_Expand(name, count, show_name, 0, false);
    }
    if (strcmp(command, "open") == 0) {
        return stream_open(part);
    }
    return stream_use(command, name[0], part[2]);
}

/* Divides a line at its tabs, and obeys it. A part can be empty. */
static void obey_line(char *line)
{
    char *part[MOST_PARTS] = {"", "", "", ""};

    line[strcspn(line, "\r\n")] = 0;
    for (int i = 0; line && i < MOST_PARTS; i++) {
        part[i] = line;
        line = strchr(line, '\t');
        if (line) {
            *line = 0;
            line++;
        }
    }
    printf("= %x\n", (unsigned)obey(part));
}

static bool open_disc(const char *name)
{
    static struct adfs adfs;
    static struct fat fat;
    static struct block_device device;

    if (!image_open(name, &device)) {
        return false;
    }
    if (adfs_open(&adfs, &device) >= 0) {
        filing_device_add_adfs(&adfs.volume);
    } else if (fat_open(&fat, &device) >= 0) {
        filing_device_add_host(&fat.volume);
    } else {
        return false;
    }
    return filing_device_start() >= 0;
}

int main(int count, char **arguments)
{
    static char line[LINE_SIZE];

    Error_Initialise();
    Store_Initialise(MODULES_START, HEAP_START, HEAP_START, FILE_TOOL_MEMORY);
    IO_Initialise();
    GlobalString_Initialise(1024);
    if (count != 2 || !open_disc(arguments[1])) {
        (void)fprintf(stderr, "usage: file_tool IMAGE\n");
        return EXIT_FAILURE;
    }
    while (fgets(line, sizeof line, stdin)) {
        obey_line(line);
    }
    return image_close() ? EXIT_SUCCESS : EXIT_FAILURE;
}
