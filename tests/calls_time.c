/* Makes the recorded calls of TimeAndDate. calls.h explains them. */
#include "calls.h"

/* Those that return errors. */
/* NOLINTNEXTLINE(readability-function-size): it is a table */
static bool call_time(const struct call *call, uint32_t *result)
{
    const uint32_t *a = call->arguments;

    switch (call->procedure) {
    case P_TimeAndDate_IsSet:
        *result = (uint32_t)TimeAndDate_IsSet();
        break;
    case P_TimeAndDate_BinaryTime:
        *result = (uint32_t)TimeAndDate_BinaryTime(AT(a[0]));
        break;
    case P_TimeAndDate_SetBinaryTime:
        *result = (uint32_t)TimeAndDate_SetBinaryTime(AT(a[0]));
        break;
    case P_TimeAndDate_BinaryTimeOfParts:
        *result = (uint32_t)TimeAndDate_BinaryTimeOfParts(AT(a[0]), a[1], a[2], a[3], a[4], a[5],
                                                          a[6], a[7]);
        break;
    case P_TimeAndDate_BinaryTimeOfStandardTime:
        *result = (uint32_t)TimeAndDate_BinaryTimeOfStandardTime(AT(a[0]), AT(a[1]), a[2]);
        break;
    case P_TimeAndDate_BinaryTimeOfTextualTime:
        *result = (uint32_t)TimeAndDate_BinaryTimeOfTextualTime(AT(a[0]), AT(a[1]), a[2]);
        break;
    case P_TimeAndDate_StandardTimeOfBinaryTime:
        *result =
            (uint32_t)TimeAndDate_StandardTimeOfBinaryTime(AT(a[0]), a[1], AT(a[2]), AT(a[3]));
        break;
    case P_TimeAndDate_TextualTimeOfBinaryTime:
        *result = (uint32_t)TimeAndDate_TextualTimeOfBinaryTime(AT(a[0]), a[1], AT(a[2]), AT(a[3]));
        break;
    case P_TimeAndDate_StandardTime:
        *result = (uint32_t)TimeAndDate_StandardTime(AT(a[0]), a[1], AT(a[2]));
        break;
    case P_TimeAndDate_Time:
        *result = (uint32_t)TimeAndDate_Time(AT(a[0]), a[1], AT(a[2]));
        break;
    case P_TimeAndDate_Date:
        *result = (uint32_t)TimeAndDate_Date(AT(a[0]), a[1], AT(a[2]));
        break;
    case P_TimeAndDate_TimeAndDate:
        *result = (uint32_t)TimeAndDate_TimeAndDate(AT(a[0]), a[1], AT(a[2]));
        break;
    default:
        return false;
    }
    return true;
}

/* Those that signal them. */
/* NOLINTNEXTLINE(readability-function-size): it is a table */
static bool call_time_signal(const struct call *call, uint32_t *result)
{
    const uint32_t *a = call->arguments;

    switch (call->procedure) {
    case P_TimeAndDate_XBinaryTime:
        TimeAndDate_XBinaryTime(AT(a[0]));
        break;
    case P_TimeAndDate_XSetBinaryTime:
        TimeAndDate_XSetBinaryTime(AT(a[0]));
        break;
    case P_TimeAndDate_XBinaryTimeOfStandardTime:
        TimeAndDate_XBinaryTimeOfStandardTime(AT(a[0]), AT(a[1]), a[2]);
        break;
    case P_TimeAndDate_XBinaryTimeOfTextualTime:
        TimeAndDate_XBinaryTimeOfTextualTime(AT(a[0]), AT(a[1]), a[2]);
        break;
    case P_TimeAndDate_XStandardTimeOfBinaryTime:
        *result = TimeAndDate_XStandardTimeOfBinaryTime(AT(a[0]), a[1], AT(a[2]));
        break;
    case P_TimeAndDate_XTextualTimeOfBinaryTime:
        *result = TimeAndDate_XTextualTimeOfBinaryTime(AT(a[0]), a[1], AT(a[2]));
        break;
    case P_TimeAndDate_XTime:
        *result = TimeAndDate_XTime(AT(a[0]), a[1]);
        break;
    case P_TimeAndDate_XStandardTime:
        *result = TimeAndDate_XStandardTime(AT(a[0]), a[1]);
        break;
    case P_TimeAndDate_XDate:
        *result = TimeAndDate_XDate(AT(a[0]), a[1]);
        break;
    case P_TimeAndDate_XTimeAndDate:
        *result = TimeAndDate_XTimeAndDate(AT(a[0]), a[1]);
        break;
    default:
        return false;
    }
    return true;
}

bool calls_time(const struct call *call, uint32_t *result)
{
    return call_time(call, result) || call_time_signal(call, result);
}
