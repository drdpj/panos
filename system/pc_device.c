/* The device "pc:", whose files are the programs that are in the kernel. They are the commands of
   the small prompt. Panos finds them as it finds any others: "dir" is the file "pc:dir-rif", if
   "pc:" is in the path. The files have nothing in them, as Loader_RunFile knows the names. */
#include "../native/run.h"
#include "../panos/device.h"
#include "../panos/file.h"
#include "../panos/machine.h"
#include "../panos/program_private.h"
#include "programs.h"
#include "prompt.h"

enum {
    FILE_ILLEGAL_OPERATION = 0x1F,
    FILE_NOT_FOUND = 3,
    TYPE_FILES = 61, /* as disc/filing_driver.c has them */
    TYPE_UNKNOWN = 10,
    NAME_COUNT = 40,
};

static const char device_name[] = "pc";
static const char extension[] = "-rif";

static result_t error(uint32_t code, const char *name, uint32_t count)
{
    return Error_WithText(FACILITY_FILE, code, name, count);
}

/* Finds the program that a file is, by its name without the device. */
static const struct prompt_command *find(const char *name, uint32_t count)
{
    const uint32_t extension_length = sizeof extension - 1;
    uint32_t length = String_LengthC(name, count);

    if (length <= extension_length ||
        !String_EqualNoCaseCC(name + length - extension_length, extension_length, extension,
                              extension_length)) {
        return 0;
    }
    return prompt_find(name, length - extension_length);
}

/* ---- The driver ---- */

/* The only directory is the device itself. */
static result_t get_information(const char *data, uint32_t count,
                                struct driver_information *information)
{
    const struct driver_information file = {.kind = FILE_IS_FILE};
    const struct driver_information directory = {.kind = FILE_IS_DIRECTORY};

    if (String_LengthC(data, count) == 0) {
        *information = directory;
        return 0;
    }
    if (!find(data, count)) {
        return error(FILE_NOT_FOUND, data, count);
    }
    *information = file;
    return 0;
}

static result_t list(address_t *files)
{
    *files = NIL;
    for (uint32_t i = 0; prompt_command(i); i++) {
        const char *name = prompt_command(i)->name;
        const struct listed_file empty = {.next = *files};
        address_t address;

        Storage_Allocate(&address, sizeof(struct listed_file));
        if (address == NIL) {
            return PANOS_ERROR(FACILITY_IO, IO_NO_ROOM);
        }
        struct listed_file *file = AT(address);
        *file = empty;
        String_ConcatCC(name, String_LengthS(name), extension, sizeof extension, file->name,
                        sizeof file->name);
        *files = address;
    }
    return 0;
}

static result_t give_name(const char *data, uint32_t count, struct driver_text *text)
{
    char whole[NAME_COUNT * 4];

    String_ConcatCC(device_name, sizeof device_name, ":", 1, whole, sizeof whole);
    String_ConcatCC(whole, sizeof whole, data, count, whole, sizeof whole);
    uint32_t length = String_LengthC(whole, sizeof whole);
    if (length > text->count) {
        return PANOS_BUFFER_ERROR(FACILITY_FILE);
    }
    String_CopyCC(whole, sizeof whole, text->text, text->count);
    text->count = length;
    return 0;
}

static result_t driver(uint32_t function, const char *name, uint32_t name_count, const char *data,
                       uint32_t data_count, void *parameter)
{
    const struct device_type type = {.flags = TYPE_FILES, .unknown = TYPE_UNKNOWN};

    (void)name;
    (void)name_count;
    switch (function) {
    case DRIVER_ADDED:
    case DRIVER_REMOVED:
        return 0;
    case DRIVER_GET_INFORMATION:
        return get_information(data, data_count, parameter);
    case DRIVER_LIST:
        return list(parameter);
    case DRIVER_TYPE:
        *(struct device_type *)parameter = type;
        return 0;
    case DRIVER_FULL_NAME:
        return give_name(data, data_count, parameter);
    default:
        return error(FILE_ILLEGAL_OPERATION, data, data_count);
    }
}

/* ---- Running ---- */

/* Runs a program, if it is one of these. Its commands want the rest of the line as the user would
   type it to the small prompt. */
static bool run(result_t *ended, const struct program_request *request)
{
    const uint32_t prefix = sizeof device_name; /* with the ':' */
    char line[256];

    if (request->file.count <= prefix || request->file.text[prefix - 1] != ':' ||
        !String_EqualNoCaseCC(request->file.text, prefix - 1, device_name, prefix - 1)) {
        return false;
    }
    const struct prompt_command *command =
        find(request->file.text + prefix, request->file.count - prefix);
    if (!command) {
        return false;
    }
    String_CopyCC(request->arguments.text, request->arguments.count, line + 1, sizeof line - 2);
    line[0] = ' ';
    line[sizeof line - 1] = 0;
    *ended =
        programs_run(command->procedure, command->wants_argument || line[1] == 0 ? line + 1 : line);
    return true;
}

/* Adds the device. */
void pc_device_start(void)
{
    loader_own_program = run;
    loader_is_native = native_is_program;
    loader_run_native = native_run;
    (void)IO_AddDevice(device_name, sizeof device_name, driver);
}
