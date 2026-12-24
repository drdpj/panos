/* TimeAndDate: the same as time_and_date.c, but an error is signalled and not returned. Those that
   give a text return its length. From Panos 1.40, module 7. */
#include "time_and_date.h"

/* Acorn: 01546 */
void TimeAndDate_XBinaryTime(struct time_stamp *stamp)
{
    result_t result = TimeAndDate_BinaryTime(stamp);

    if (result < 0) {
        Handler_SystemSignal(result, 1);
    }
}

/* Acorn: 0155E */
void TimeAndDate_XSetBinaryTime(const struct time_stamp *stamp)
{
    result_t result = TimeAndDate_SetBinaryTime(stamp);

    if (result < 0) {
        Handler_SystemSignal(result, 1);
    }
}

/* Acorn: 01576 */
void TimeAndDate_XBinaryTimeOfStandardTime(struct time_stamp *stamp, const char *text,
                                           uint32_t count)
{
    result_t result = TimeAndDate_BinaryTimeOfStandardTime(stamp, text, count);

    if (result < 0) {
        Handler_SystemSignal(result, 3);
    }
}

/* Acorn: 01594 */
void TimeAndDate_XBinaryTimeOfTextualTime(struct time_stamp *stamp, const char *text,
                                          uint32_t count)
{
    result_t result = TimeAndDate_BinaryTimeOfTextualTime(stamp, text, count);

    if (result < 0) {
        Handler_SystemSignal(result, 3);
    }
}

/* Acorn: 015B2 */
uint32_t TimeAndDate_XStandardTimeOfBinaryTime(char *text, uint32_t count,
                                               const struct time_stamp *stamp)
{
    uint32_t length = 0;
    result_t result = TimeAndDate_StandardTimeOfBinaryTime(text, count, &length, stamp);

    if (result < 0) {
        Handler_SystemSignal(result, 3);
    }
    return length;
}

/* Acorn: 015D6 */
uint32_t TimeAndDate_XTextualTimeOfBinaryTime(char *text, uint32_t count,
                                              const struct time_stamp *stamp)
{
    uint32_t length = 0;
    result_t result = TimeAndDate_TextualTimeOfBinaryTime(text, count, &length, stamp);

    if (result < 0) {
        Handler_SystemSignal(result, 3);
    }
    return length;
}

/* Acorn: 015FA */
uint32_t TimeAndDate_XTime(char *text, uint32_t count)
{
    uint32_t length = 0;
    result_t result = TimeAndDate_Time(text, count, &length);

    if (result < 0) {
        Handler_SystemSignal(result, 2);
    }
    return length;
}

/* Acorn: 0161B */
uint32_t TimeAndDate_XStandardTime(char *text, uint32_t count)
{
    uint32_t length = 0;
    result_t result = TimeAndDate_StandardTime(text, count, &length);

    if (result < 0) {
        Handler_SystemSignal(result, 2);
    }
    return length;
}

/* Acorn: 0163C */
uint32_t TimeAndDate_XDate(char *text, uint32_t count)
{
    uint32_t length = 0;
    result_t result = TimeAndDate_Date(text, count, &length);

    if (result < 0) {
        Handler_SystemSignal(result, 2);
    }
    return length;
}

/* Acorn: 0165D */
uint32_t TimeAndDate_XTimeAndDate(char *text, uint32_t count)
{
    uint32_t length = 0;
    result_t result = TimeAndDate_TimeAndDate(text, count, &length);

    if (result < 0) {
        Handler_SystemSignal(result, 2);
    }
    return length;
}
