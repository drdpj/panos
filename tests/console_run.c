/* Compares the console driver with what Acorn's did with the same keys. */
#include "script.h"
#include "../panos/device.h"
#include "tests.h"

struct session {
    const char *tabs;
    uint32_t tab_count;
    const uint32_t *keys; /* characters, or errors */
    uint32_t key_count;
    /* G takes a character, and g looks at one. R and r do the same, but raw.
       P writes the character after it. */
    const char *operations;
    uint32_t operation_count;

    /* What Acorn's code did. */
    const uint32_t *results; /* one for each operation */
    uint32_t keys_used;
    const char *written;
    uint32_t written_count;
    uint32_t output;       /* the last value for OS_BYTE 3 */
    uint32_t output_calls; /* how many times it called OS_BYTE 3 */
    uint32_t column;       /* where it thought that the cursor was. This isn't compared */
};

#include "console_vectors.h"

enum {
    OSBYTE_SET_OUTPUT = 3,
    OSBYTE_READ_KEY = 129,
    ESCAPE = 27,
};

static const struct session *session;
static bool wrong;
static uint32_t keys_used;
static uint32_t written;
static uint32_t output;
static uint32_t output_calls;

/* ---- The script ---- */

static void test_write(uint8_t c)
{
    if (written >= session->written_count || (uint8_t)session->written[written] != c) {
        wrong = true;
    }
    written++;
}

/* Gives the next key as OS_BYTE 129 would. After the last there is only Escape. */
static result_t next_key(uint32_t *x, uint32_t *y, uint32_t *carry)
{
    const uint32_t escape = (uint32_t)PANOS_ERROR(FACILITY_IO, IO_ESCAPE);
    uint32_t key = keys_used < session->key_count ? session->keys[keys_used] : escape;

    keys_used++;
    if (key == escape) {
        *carry = 1;
        *y = ESCAPE;
        return 0;
    }
    if ((result_t)key < 0) {
        return (result_t)key;
    }
    *x = key;
    *y = 0;
    return 0;
}

static result_t test_byte(uint32_t a, uint32_t *x, uint32_t *y, uint32_t *carry)
{
    *carry = 0;
    if (a == OSBYTE_READ_KEY) {
        return next_key(x, y, carry);
    }
    if (a == OSBYTE_SET_OUTPUT) {
        uint32_t old_output = output;

        output = *x;
        *x = old_output;
        output_calls++;
    }
    return 0;
}

static const struct script console_script = {.write = test_write, .byte = test_byte};

/* ---- The sessions ---- */

/* Does the operation at an index, and moves the index past it. */
static result_t operate(uint32_t *index)
{
    char operation = session->operations[*index];

    ++*index;
    switch (operation) {
    case 'G':
    case 'g':
        return Console_Get(operation == 'G');
    case 'R':
    case 'r':
        return Console_GetRaw(operation == 'R');
    default:
        ++*index;
        return Console_Put((uint8_t)session->operations[*index - 1]);
    }
}

/* Runs the session, and returns true if everything was the same. */
static bool run_session(void)
{
    uint32_t index = 0;

    wrong = false;
    keys_used = 0;
    written = 0;
    output = 0;
    output_calls = 0;
    Console_Initialise();
    if (Device_SetTabs(session->tabs, session->tab_count) != 0) {
        return false;
    }
    for (uint32_t i = 0; index < session->operation_count; i++) {
        if ((uint32_t)operate(&index) != session->results[i]) {
            wrong = true;
        }
    }
    return !wrong && written == session->written_count && keys_used == session->keys_used &&
           output == session->output && output_calls == session->output_calls;
}

void console_tests(struct report *report)
{
    report->total = sizeof sessions / sizeof *sessions;
    report->failed = 0;
    script = &console_script;
    for (uint32_t i = 0; i < report->total; i++) {
        session = &sessions[i];
        if (!run_session()) {
            report_failure(report, i);
        }
    }
    script = 0;
}
