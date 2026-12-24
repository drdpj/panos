/* The library of Pascal programs: opening and closing files. A file that is a parameter of the
   program gets its name from the command, as in "prog -data myfile". Others are only needed while
   the program runs, but they are on the disc too. */
#include "../panos/decode_arg.h"
#include "../panos/file.h"
#include "pascal_library.h"

enum {
    MOST_PASCAL_FILES = 32,
    DISC_FLAG = 32, /* of a device that has files */
    LONGEST_KEYS = 1024,
};

static struct pascal_file files[MOST_PASCAL_FILES];

struct pascal_file *pascal_file_number(uint32_t number)
{
    return number < MOST_PASCAL_FILES ? &files[number] : 0;
}

struct pascal_file *pascal_find_file(address_t value)
{
    for (uint32_t i = 0; i < MOST_PASCAL_FILES; i++) {
        if (files[i].is_used && files[i].buffer == value) {
            return &files[i];
        }
    }
    pascal_fail("A file is used before RESET or REWRITE");
}

struct pascal_file *pascal_new_file(address_t variable, uint32_t size)
{
    for (uint32_t i = 0; i < MOST_PASCAL_FILES; i++) {
        struct pascal_file *const file = &files[i];

        if (file->is_used) {
            continue;
        }
        *file = (struct pascal_file){
            .is_used = true,
            .variable = variable,
            .size = size != 0 ? size : 1,
            .is_text = size == 0,
        };
        file->buffer = pascal_new(&file->size);
        *(address_t *)AT(variable) = file->buffer;
        return file;
    }
    pascal_fail("Too many files are open");
}

struct pascal_file *pascal_file_of(address_t variable, uint32_t size)
{
    const address_t value = *(const address_t *)AT(variable);

    for (uint32_t i = 0; i < MOST_PASCAL_FILES; i++) {
        if (files[i].is_used && files[i].variable == variable && files[i].buffer == value) {
            return &files[i];
        }
    }
    return pascal_new_file(variable, size);
}

/* ---- Opening ---- */

/* "pas07-tmp" and so on. The number is that of the file here. */
static void make_name(struct pascal_file *file)
{
    static const char pattern[] = "pas00-tmp";
    const uint32_t number = (uint32_t)(file - files);

    file->name_length = sizeof pattern - 1;
    bytes_copy((uint8_t *)file->name, (const uint8_t *)pattern, sizeof pattern);
    file->name[3] = (char)('0' + (number / 10));
    file->name[4] = (char)('0' + (number % 10));
    file->is_temporary = true;
}

/* Finds the stream for a file. A temporary file that was never written is empty. */
static result_t find_stream(const struct pascal_file *file, enum pascal_mode mode)
{
    if (mode == MODE_WRITING) {
        return IO_FindOutput(file->name, file->name_length);
    }
    return IO_FindInput(file->name, file->name_length);
}

static void create_empty(const struct pascal_file *file)
{
    const result_t stream = IO_FindOutput(file->name, file->name_length);

    if (stream >= 0) {
        (void)IO_CloseStream((stream_t)stream);
    }
}

void pascal_open(struct pascal_file *file, enum pascal_mode mode)
{
    struct device_type type = {0};
    result_t stream;

    if (file->is_standard) { /* it is always open */
        file->mode = mode;
        return;
    }
    pascal_close_file(file);
    if (file->name_length == 0) {
        make_name(file);
        if (mode == MODE_READING) {
            create_empty(file);
        }
    }
    stream = find_stream(file, mode);
    if (stream < 0) {
        pascal_fail_file(mode == MODE_READING ? "Can't reset " : "Can't rewrite ", file, stream);
    }
    (void)IO_StreamType(&type, (stream_t)stream);
    file->is_console = (type.flags & DISC_FLAG) == 0;
    file->stream = (stream_t)stream;
    file->mode = mode;
    file->is_loaded = false;
    file->is_at_end = false;
    file->is_at_line_end = false;
    file->is_in_line = false;
}

/* ---- Closing ---- */

void pascal_close_file(struct pascal_file *file)
{
    if (file->mode == MODE_CLOSED || file->is_standard) {
        return;
    }
    if (file->mode == MODE_WRITING && file->is_text && file->is_in_line && !file->is_console) {
        pascal_put_character(file, '\n'); /* every line of a text has an end */
    }
    file->mode = MODE_CLOSED;
    (void)IO_CloseStream(file->stream);
}

static void forget(struct pascal_file *file)
{
    pascal_close_file(file);
    if (file->is_temporary) {
        (void)File_DeleteFile(file->name, file->name_length);
    }
    file->is_used = false;
}

/* A procedure ends. Its frame is at the address in the argument, and all below that goes. */
uint32_t pascal_close(const uint32_t *arguments)
{
    const address_t end_of_stack = ADDRESS_OF(arguments);

    for (uint32_t i = 0; i < MOST_PASCAL_FILES; i++) {
        if (files[i].is_used && files[i].variable >= end_of_stack &&
            files[i].variable < arguments[0]) {
            const address_t buffer = files[i].buffer;

            forget(&files[i]);
            (void)lib_free(&buffer);
        }
    }
    return 0;
}

void pascal_finish(void)
{
    for (uint32_t i = 0; i < MOST_PASCAL_FILES; i++) {
        if (files[i].is_used) {
            forget(&files[i]);
        }
    }
}

/* ---- The program's parameters ---- */

/* The variable's address, the size of an element, and the name with its length before it. */
uint32_t pascal_associate(const uint32_t *arguments)
{
    const char *const name = AT(arguments[2]);
    struct pascal_file *const file = pascal_new_file(arguments[0], arguments[1]);
    const uint32_t length = (uint8_t)name[0];

    file->name_length = length < LONGEST_PASCAL_NAME ? length : LONGEST_PASCAL_NAME;
    bytes_copy((uint8_t *)file->name, (const uint8_t *)name + 1, file->name_length);
    return 0;
}

static bool is_named(const struct pascal_file *file, const char *name)
{
    return String_EqualCC(file->name, file->name_length, name, String_LengthS(name));
}

static uint32_t add_text(char *keys, uint32_t length, const char *text, uint32_t count)
{
    for (uint32_t i = 0; i < count && length < LONGEST_KEYS; i++) {
        keys[length] = text[i];
        length++;
    }
    return length;
}

/* Input and output needn't be given. All others must be. */
static address_t decode_arguments(void)
{
    static char keys[LONGEST_KEYS];
    uint32_t length = 0;
    address_t decoded = 0;

    for (uint32_t i = 0; i < MOST_PASCAL_FILES; i++) {
        if (files[i].is_used) {
            const bool may_be_absent =
                is_named(&files[i], "INPUT") || is_named(&files[i], "OUTPUT");
            const char *const kind = may_be_absent ? "/K " : "/A/K ";

            length = add_text(keys, length, files[i].name, files[i].name_length);
            length = add_text(keys, length, kind, String_LengthS(kind));
        }
    }
    if (DecodeArg_DecodeInit(&decoded, keys, length, library_line.text, library_line.length) != 0) {
        pascal_fail_with("The program needs these: ", keys, length);
    }
    return decoded;
}

/* Gives a file the name that the command has for it. Returns false if there is none. */
static bool take_name(struct pascal_file *file, address_t decoded)
{
    char name[LONGEST_PASCAL_NAME];
    uint32_t count = 0;
    uint32_t length = 0;

    if (DecodeArg_GetNumberOfValues(&count, file->name, file->name_length, decoded) < 0 ||
        count == 0 ||
        DecodeArg_GetStringArg(name, sizeof name, &length, file->name, file->name_length, 1,
                               decoded) < 0) {
        return false;
    }
    bytes_copy((uint8_t *)file->name, (const uint8_t *)name, length);
    file->name_length = length;
    return true;
}

static void use_standard(struct pascal_file *file, bool is_input)
{
    struct device_type type = {0};

    file->stream = (stream_t)(is_input ? IO_InputStream() : IO_OutputStream());
    (void)IO_StreamType(&type, file->stream);
    file->is_console = (type.flags & DISC_FLAG) == 0;
    file->is_standard = true;
    file->mode = is_input ? MODE_READING : MODE_WRITING;
}

/* All the parameters are known now. Input and output are open from the start. */
uint32_t pascal_associate_complete(const uint32_t *arguments)
{
    const address_t decoded = decode_arguments();

    (void)arguments;
    for (uint32_t i = 0; i < MOST_PASCAL_FILES; i++) {
        struct pascal_file *const file = &files[i];

        if (!file->is_used) {
            continue;
        }
        const bool is_input = is_named(file, "INPUT");
        const bool is_output = is_named(file, "OUTPUT");
        const bool has_name = take_name(file, decoded);
        if ((is_input || is_output) && !has_name) {
            use_standard(file, is_input);
        } else if (is_input || is_output) {
            pascal_open(file, is_input ? MODE_READING : MODE_WRITING);
        }
    }
    (void)DecodeArg_DecodeEnd(decoded);
    return 0;
}
