/* Program: finding a program and running it. From Panos 1.40, module 37 (10EDE to 11266, and 11335
   to 11365). */
#include "io.h"
#include "program_private.h"
#include "utils.h"

enum {
    PATH_SIZE = 256,          /* of the list of directories */
    FILE_NAME_SIZE = 164,     /* the longest name of a file */
    FILE_NO_NAME = 12,        /* an error of FACILITY_FILE: the name is empty */
    COMMAND_FILE_START = '$', /* the first byte of each kind of program */
    IMAGE_START = 0x80,
};

/* The directories to look in, with spaces or commas between them. */
static char commands_path[PATH_SIZE];

/* Acorn: 1152B, where the original also makes the errors that program_wants.c compares with */
void Program_Initialise(void)
{
    program_running = 0;
    commands_path[0] = 0;
}

/* Acorn: 11335 */
result_t Program_SetKnownCommandsPath(const char *path, uint32_t count)
{
    if (String_LengthC(path, count) > sizeof commands_path) {
        return Program_Error(PROGRAM_LONG_PATH, "", 1);
    }
    String_CopyCC(path, count, commands_path, sizeof commands_path);
    return 0;
}

/* ---- Names ---- */

/* Does a name say by itself where its file is? */
static bool says_where(const char *name, uint32_t length)
{
    for (uint32_t i = 0; i < length; i++) {
        if (name[i] == '$' || name[i] == ':' || name[i] == '&' || name[i] == '@') {
            return true;
        }
    }
    return false;
}

/* ---- Files ---- */

/* A file that has been found. */
struct candidate {
    char name[FILE_NAME_SIZE];
    struct file_information information;
};

/* Is there a file with this name and extension? Acorn: 10EDE */
static bool is_file(struct candidate *candidate, const char *name, uint32_t count,
                    const char *extension)
{
    struct time_stamp date;

    if (extension[0] != 0) {
        String_ConcatCC(name, count, extension, String_LengthS(extension), candidate->name,
                        sizeof candidate->name);
    } else {
        String_CopyCC(name, count, candidate->name, sizeof candidate->name);
    }
    return File_GetFileInformation(&candidate->information, &date, candidate->name,
                                   sizeof candidate->name) == FILE_IS_FILE;
}

/* Finds out from its first byte which kind of program a file is. */
static result_t find_action(program_action_t *action, const struct candidate *candidate)
{
    static const char message[] = "Program - failed to close file";
    result_t stream = IO_FindInput(candidate->name, sizeof candidate->name);
    result_t result = 0;

    if (stream < 0) {
        return stream;
    }
    result_t first = IO_SReadByte((stream_t)stream);
    if (first == COMMAND_FILE_START) {
        *action = Command_ObeyFile;
    } else if (first == IMAGE_START) {
        *action = Loader_RunFile;
    } else {
        result = Program_Error(PROGRAM_WRONG_FILE, candidate->name, sizeof candidate->name);
    }
    if (IO_CloseStream((stream_t)stream) < 0) {
        Debug_Panic(message, sizeof message - 1);
    }
    return result;
}

/* Runs the program with this name in the file system. With an extension, the file can be of either
   kind. Without one, tries first for "name-cmd" and then for "name-rif", and believes them.
   Returns false if there is no such file. If there is, sets *result.

   DIFFERENT: in the last case the original takes *result for an error of its own, though nothing
   has set it. So if there was something negative on the stack, that is returned, and the program
   isn't run. Acorn: 10F3E */
static bool run_if_found(result_t *result, result_t *ended, const char *file, uint32_t count,
                         const struct program_request *request)
{
    struct candidate candidate;
    struct program_request found = *request;
    program_action_t action = Loader_RunFile;
    result_t error = 0;

    if (Utils_HasExtension(file, count)) {
        if (!is_file(&candidate, file, count, "")) {
            return false;
        }
        error = find_action(&action, &candidate);
    } else if (is_file(&candidate, file, count, "-cmd")) {
        action = Command_ObeyFile;
    } else if (!is_file(&candidate, file, count, "-rif")) {
        return false;
    }
    if (error < 0) {
        *result = Program_ThroughProgram(error);
        return true;
    }
    found.file.text = candidate.name;
    found.file.count = sizeof candidate.name;
    found.information = &candidate.information;
    *result = Program_Perform(action, ended, &found);
    return true;
}

/* ---- The path ---- */

/* Makes the name of a file in a directory. */
static void add_name(char *directory, const char *name, uint32_t count)
{
    char last = directory[String_LengthC(directory, FILE_NAME_SIZE) - 1];

    if (last != '.' && last != ':') {
        String_ConcatCC(directory, FILE_NAME_SIZE, ".", 2, directory, FILE_NAME_SIZE);
    }
    String_ConcatCC(directory, FILE_NAME_SIZE, name, count, directory, FILE_NAME_SIZE);
}

/* Finds a program and runs it. A name without a directory is looked for in each directory of the
   path. If "file" is somewhere, but it can't be run, the search ends there. Acorn: 11083 */
result_t Program_Execute(result_t *ended, const char *file, uint32_t file_count, const char *name,
                         uint32_t name_count, const char *arguments, uint32_t arguments_count)
{
    const struct program_request request = {
        .name = {name, name_count},
        .arguments = {arguments, arguments_count},
    };
    char path[FILE_NAME_SIZE];
    uint32_t length = String_LengthC(file, file_count);
    uint32_t index = 0;
    result_t result = 0;

    if (length == 0) {
        return Error_WithText(FACILITY_FILE, FILE_NO_NAME, "", 1);
    }
    if (says_where(file, length)) {
        return run_if_found(&result, ended, file, file_count, &request)
                   ? result
                   : Program_Error(PROGRAM_NOT_FOUND, file, file_count);
    }
    if (commands_path[0] == 0) {
        return Program_Error(PROGRAM_NO_COMMANDS, "", 1);
    }
    while (Utils_ExtractElement(commands_path, sizeof commands_path, &index, path, sizeof path)) {
        add_name(path, file, file_count);
        if (run_if_found(&result, ended, path, sizeof path, &request)) {
            return result;
        }
    }
    return Program_Error(PROGRAM_NOT_FOUND, file, file_count);
}

/* The same, but what the program ended with is returned. Acorn: 111D8 */
result_t Program_CallRunOrObey(const char *name, uint32_t name_count, const char *file,
                               uint32_t file_count, const char *arguments, uint32_t arguments_count)
{
    result_t ended = 0;
    result_t result =
        Program_Execute(&ended, file, file_count, name, name_count, arguments, arguments_count);

    return result < 0 ? result : ended;
}

/* The same, for a program that has the name of its file. Acorn: 1122A */
result_t Program_Invoke(const char *name, uint32_t name_count, const char *arguments,
                        uint32_t arguments_count)
{
    return Program_CallRunOrObey(name, name_count, name, name_count, arguments, arguments_count);
}
