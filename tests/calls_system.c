/* The files, clock and last error of the machine, for the recorded calls of Error and
   GlobalString. error_original.py puts the same in place of Acorn's. */
#include "calls.h"

/* What to answer when a file is asked for. The recordings use these numbers. */
enum {
    FILE_MISSING = 0,
    FILE_UNREADABLE = 2, /* it is there, but loading it fails */
};

enum {
    FILE_NOT_FOUND = 3,
};

struct text {
    const char *bytes;
    uint32_t length;
};

struct file {
    uint32_t kind;
    struct text content;
};

static struct time_stamp now;
static struct text last_error;
static struct file files[2]; /* "!PError" and "$.!PError" */

/* A session begins. Nothing is set, and no error texts are loaded. */
void calls_start_system(void)
{
    const struct text nothing = {"", 0};

    now.low = 0;
    now.high = 0;
    last_error = nothing;
    files[0].kind = FILE_MISSING;
    files[1].kind = FILE_MISSING;
    Error_ForgetTexts();
}

/* Sets what to answer. Returns false if the recording isn't about this. */
bool calls_set_system(const struct call *call)
{
    const struct text text = {call->text, call->text_length};

    switch (call->procedure) {
    case P_CLOCK:
        now.low = call->arguments[0];
        now.high = call->arguments[1];
        return true;
    case P_LAST_ERROR:
        last_error = text;
        return true;
    case P_FILE:
        files[call->arguments[0]].kind = call->arguments[1];
        files[call->arguments[0]].content = text;
        return true;
    default:
        return false;
    }
}

static void copy(const struct text *from, char *to, uint32_t count)
{
    for (uint32_t i = 0; i < from->length && i < count; i++) {
        to[i] = from->bytes[i];
    }
}

/* ---- What the script gives ---- */

uint32_t calls_last_error(char *text, uint32_t size)
{
    copy(&last_error, text, size);
    return last_error.length < size ? last_error.length : size;
}

void calls_read_clock(struct time_stamp *stamp)
{
    *stamp = now;
}

void calls_set_clock(const struct time_stamp *stamp)
{
    calls_write('C');
    for (int i = 0; i < 4; i++) {
        calls_write((uint8_t)(stamp->low >> (8 * i)));
    }
    calls_write((uint8_t)stamp->high); /* the clock has only 5 bytes */
}

static const struct file *find_file(const char *name, uint32_t count)
{
    for (uint32_t i = 0; i < count; i++) {
        calls_write((uint8_t)name[i]);
    }
    calls_write('|');
    return &files[name[0] == '$'];
}

result_t calls_file_information(struct file_information *information, const char *name,
                                uint32_t count)
{
    const struct file *file = find_file(name, count);

    if (file->kind == FILE_MISSING) {
        return PANOS_ERROR(FACILITY_FILE, FILE_NOT_FOUND);
    }
    information->length = file->content.length;
    return 1;
}

result_t calls_load_file(const char *name, uint32_t count, uint32_t length, address_t address)
{
    const struct file *file = find_file(name, count);

    if (file->kind == FILE_UNREADABLE) {
        return PANOS_ERROR(FACILITY_FILE, FILE_NOT_FOUND);
    }
    copy(&file->content, AT(address), length);
    return 0;
}
