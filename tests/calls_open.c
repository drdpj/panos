/* The file that the recorded streams use. stream_original.py has the same. Each thing that is done
   to it is recorded: a letter, where, and how long. */
#include "calls.h"

enum {
    LARGEST = 16384,
    TEST_ERROR = 99,
};

static uint8_t content[LARGEST];
static uint32_t size;
static uint32_t failing;     /* the letter of what should fail, or 0 */
static uint32_t before_that; /* how many times it works first */

enum {
    MOST_TEXTS = 32,
};

static const struct call
    *texts[MOST_TEXTS]; /* each has a path, a zero byte and what is in the file */
static uint32_t text_count;

void calls_forget_open_file(void)
{
    size = 0;
    failing = 0;
    text_count = 0;
}

bool calls_choose_file(const char *path)
{
    const uint32_t path_length = String_LengthS(path);

    for (uint32_t i = text_count; i > 0; i--) {
        const char *text = texts[i - 1]->text;
        uint32_t length = String_LengthS(text);

        if (String_EqualNoCaseCC(text, length, path, path_length)) {
            size = texts[i - 1]->text_length - length - 1;
            for (uint32_t j = 0; j < size; j++) {
                content[j] = (uint8_t)text[length + 1 + j];
            }
            return true;
        }
    }
    return text_count == 0;
}

/* Sets the length of the file, whose bytes then follow a pattern, or what should fail. Returns
   false if the recording isn't about this. */
bool calls_set_open_file(const struct call *call)
{
    switch (call->procedure) {
    case P_CONTENT:
        size = call->arguments[0];
        for (uint32_t i = 0; i < size; i++) {
            content[i] = (uint8_t)((i * 7) + (i >> 8));
        }
        return true;
    case P_FILE_TEXT:
        texts[text_count] = call;
        text_count++;
        return true;
    case P_FIRST_BYTE:
        content[0] = (uint8_t)call->arguments[0];
        return true;
    case P_FAIL:
        failing = call->arguments[0];
        before_that = call->arguments[1];
        return true;
    default:
        return false;
    }
}

/* Records something, and says whether it should fail. */
static bool record(char what, uint32_t offset, uint32_t length)
{
    calls_write((uint8_t)what);
    for (int i = 0; i < 4; i++) {
        calls_write((uint8_t)(offset >> (8 * i)));
    }
    for (int i = 0; i < 4; i++) {
        calls_write((uint8_t)(length >> (8 * i)));
    }
    if (failing != (uint32_t)what) {
        return false;
    }
    if (before_that != 0) {
        before_that--;
        return false;
    }
    failing = 0;
    return true;
}

static result_t result_of(bool fails)
{
    return fails ? PANOS_ERROR(FACILITY_IO, TEST_ERROR) : 0;
}

result_t calls_read_file(uint32_t file, uint32_t offset, uint32_t length, void *to, uint32_t *done)
{
    uint8_t *bytes = to;
    bool fails = record('R', offset, length);

    (void)file;
    *done = 0;
    while (!fails && *done < length && offset + *done < size) {
        bytes[*done] = content[offset + *done];
        ++*done;
    }
    return result_of(fails);
}

result_t calls_write_file(uint32_t file, uint32_t offset, uint32_t length, const void *from)
{
    const uint8_t *bytes = from;
    bool fails = record('W', offset, length);

    (void)file;
    for (; !fails && size < offset; size++) {
        content[size] = 0;
    }
    for (uint32_t i = 0; !fails && i < length; i++) {
        content[offset + i] = bytes[i];
        size = offset + i >= size ? offset + i + 1 : size;
    }
    return result_of(fails);
}

result_t calls_file_length(uint32_t file, uint32_t *length)
{
    (void)file;
    *length = size;
    return result_of(record('L', 0, 0));
}

result_t calls_flush_file(uint32_t file)
{
    (void)file;
    return result_of(record('F', 0, 0));
}

result_t calls_close_file(uint32_t file)
{
    (void)file;
    return result_of(record('C', 0, 0));
}
