/* Compares Convert with what Acorn's code did with the same arguments. */
#include "script.h"
#include "tests.h"

struct convert_test {
    int procedure;
    const char *text; /* the string to convert, for those that take one */
    uint32_t text_length;
    uint32_t count;
    uint32_t number;
    uint32_t base;

    /* What Acorn's code did. */
    enum ending ending;
    uint32_t result;
    uint32_t number_after; /* what it set its variable to */
    uint32_t signal;
    uint32_t signal_arguments;
    const char *text_after; /* the first TEXT_COMPARED bytes of the array, or null */
};

#include "convert_vectors.h"

enum {
    TEXT_SIZE = 64,
    TEXT_COMPARED = 48,
    /* Arrays and variables hold this before a call, to show what the call changes. */
    FILLER = 0xEE,
    NUMBER_FILLER = 0xEEEEEEEE,
};

static enum ending ending;
static uint32_t signal_code;
static uint32_t signal_arguments;

static void test_signal(result_t error, uint32_t arguments)
{
    ending = SIGNALLED;
    signal_code = (uint32_t)error;
    signal_arguments = arguments;
}

static void test_range_error(void)
{
    ending = RANGE_ERROR;
}

static const struct script convert_script = {
    .signal = test_signal,
    .range_error = test_range_error,
};

/* What a call left behind, apart from errors. */
struct outcome {
    uint32_t result;
    uint32_t number;
    char text[TEXT_SIZE];
};

/* Calls a procedure that converts from a string. */
static void call_from_string(const struct convert_test *test, const char *in,
                             struct outcome *outcome)
{
    int32_t integer = (int32_t)outcome->number;

    switch (test->procedure) {
    case P_StringToInteger:
        outcome->result = (uint32_t)Convert_StringToInteger(&integer, in, test->count);
        outcome->number = (uint32_t)integer;
        break;
    case P_StringToCardinal:
        outcome->result = (uint32_t)Convert_StringToCardinal(&outcome->number, in, test->count);
        break;
    case P_StringToBoolean:
        outcome->result = (uint32_t)Convert_StringToBoolean(&outcome->number, in, test->count);
        break;
    case P_XStringToInteger:
        outcome->result = (uint32_t)Convert_XStringToInteger(in, test->count);
        break;
    case P_XStringToCardinal:
        outcome->result = Convert_XStringToCardinal(in, test->count);
        break;
    case P_XStringToBoolean:
        outcome->result = Convert_XStringToBoolean(in, test->count);
        break;
    default:
        break;
    }
}

/* Calls a procedure that converts to a string. */
static void call_to_string(const struct convert_test *test, struct outcome *outcome)
{
    char *out = outcome->text;
    uint32_t count = test->count;
    uint32_t number = test->number;
    uint32_t base = test->base;
    uint32_t *length = &outcome->number;

    switch (test->procedure) {
    case P_IntegerToString:
        outcome->result =
            (uint32_t)Convert_IntegerToString(out, count, length, (int32_t)number, base);
        break;
    case P_CardinalToString:
        outcome->result = (uint32_t)Convert_CardinalToString(out, count, length, number, base);
        break;
    case P_BooleanToString:
        outcome->result = (uint32_t)Convert_BooleanToString(out, count, length, number);
        break;
    case P_XIntegerToString:
        outcome->result = Convert_XIntegerToString(out, count, (int32_t)number, base);
        break;
    case P_XCardinalToString:
        outcome->result = Convert_XCardinalToString(out, count, number, base);
        break;
    case P_XBooleanToString:
        outcome->result = Convert_XBooleanToString(out, count, number);
        break;
    default:
        break;
    }
}

/* Is what a call left behind the same as Acorn's code left? */
static bool is_same(const struct convert_test *test, const struct outcome *outcome)
{
    if (ending != test->ending) {
        return false;
    }
    if (ending == SIGNALLED &&
        (signal_code != test->signal || signal_arguments != test->signal_arguments)) {
        return false;
    }
    if (ending == RETURNED && outcome->result != test->result) {
        return false;
    }
    if (ending == RETURNED && test->procedure < P_XStringToInteger &&
        outcome->number != test->number_after) {
        return false;
    }
    for (uint32_t i = 0; test->text_after && i < TEXT_COMPARED; i++) {
        if (outcome->text[i] != test->text_after[i]) {
            return false;
        }
    }
    return true;
}

static bool passes(const struct convert_test *test)
{
    struct outcome outcome = {.result = 0, .number = NUMBER_FILLER};
    char in[TEXT_SIZE];

    for (uint32_t i = 0; i < TEXT_SIZE; i++) {
        in[i] = i <= test->text_length ? test->text[i] : (char)FILLER;
        outcome.text[i] = (char)FILLER;
    }
    ending = RETURNED;
    signal_code = 0;
    signal_arguments = 0;
    call_from_string(test, in, &outcome);
    call_to_string(test, &outcome);
    return is_same(test, &outcome);
}

void convert_tests(struct report *report)
{
    report->total = sizeof convert_calls / sizeof *convert_calls;
    report->failed = 0;
    script = &convert_script;
    for (uint32_t i = 0; i < report->total; i++) {
        if (!passes(&convert_calls[i])) {
            report_failure(report, i);
        }
    }
    script = 0;
}
