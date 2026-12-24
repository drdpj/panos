/* TimeAndDate: the clock, and the conversions between kinds of time. From Panos 1.40, module 7
   (00BCC to 0173F). time_parts.c and time_text.c do the work.

   Every text can be cut in the way that Time and Date do it: they give a part of a textual time.
   They all fail if the array is too small, and end the text with a zero byte only if there is
   room for one.

   DIFFERENT: the original stops at the end of 1999. This goes on to 2099. */
#include "time_private.h"

/* The errors. */
enum {
    TIME_NOT_SET = 0,
    TIME_BAD_STAMP = 1,
    TIME_BAD_TEXT = 2,
};

/* Which characters of a textual time are the date, and which are the time. */
enum {
    DATE_LENGTH = 9,
    TIME_START = 10,
    TEXTUAL_LENGTH = 18,
    STANDARD_LENGTH = 22,
};

/* Acorn: 00BCC */
static result_t own_error(uint32_t code)
{
    return Error_WithText(FACILITY_TIME, code, "", 1);
}

/* Acorn: 00D3F */
static bool is_valid(const struct time_stamp *stamp)
{
    struct time time;

    Time_ToParts(stamp, &time);
    return Time_IsValid(&time);
}

/* ---- The clock ---- */

/* Has the clock been set? The name is ours. Acorn: 0167E */
bool TimeAndDate_IsSet(void)
{
    struct time_stamp stamp;

    Machine_ReadClock(&stamp);
    return is_valid(&stamp);
}

/* Reads the clock. Even if it hasn't been set, and this fails, *stamp is changed. Acorn: 00FFC */
result_t TimeAndDate_BinaryTime(struct time_stamp *stamp)
{
    Machine_ReadClock(stamp);
    return is_valid(stamp) ? 0 : own_error(TIME_NOT_SET);
}

/* Acorn: 01019 */
result_t TimeAndDate_SetBinaryTime(const struct time_stamp *stamp)
{
    if (!is_valid(stamp)) {
        return own_error(TIME_BAD_STAMP);
    }
    Machine_SetClock(stamp);
    return 0;
}

/* ---- Making time stamps ---- */

/* Makes a time stamp from the parts of a time. The year is from 1900, or has two digits: see
   Time_FullYear. The name is ours.
   Acorn: 0169B */
result_t TimeAndDate_BinaryTimeOfParts(struct time_stamp *stamp, uint32_t year, uint32_t month,
                                       uint32_t day, uint32_t hour, uint32_t minute,
                                       uint32_t second, uint32_t hundredth)
{
    const struct time time = {Time_FullYear(year), month, day, hour, minute, second, hundredth};

    if (!Time_IsValid(&time)) {
        return own_error(TIME_BAD_STAMP);
    }
    Time_FromParts(&time, stamp);
    return 0;
}

/* Acorn: 01036 */
result_t TimeAndDate_BinaryTimeOfStandardTime(struct time_stamp *stamp, const char *text,
                                              uint32_t count)
{
    struct time time;

    if (!Time_ReadStandard(text, count, &time)) {
        return own_error(TIME_BAD_TEXT);
    }
    Time_FromParts(&time, stamp);
    return 0;
}

/* Acorn: 011C2 */
result_t TimeAndDate_BinaryTimeOfTextualTime(struct time_stamp *stamp, const char *text,
                                             uint32_t count)
{
    struct time time;

    if (!Time_ReadTextual(text, count, &time)) {
        return own_error(TIME_BAD_TEXT);
    }
    Time_FromParts(&time, stamp);
    return 0;
}

/* ---- Making text ---- */

/* Writes a time, and gives the characters of it from "from" up to but not including "to". "error"
   is the code to use if the time stamp isn't valid. Acorn: 013BA */
static result_t give_text(char *text, uint32_t count, uint32_t *length,
                          const struct time_stamp *stamp, uint32_t error, time_writer_t writer,
                          uint32_t from, uint32_t to)
{
    struct time time;
    char whole[TIME_TEXT_SIZE];

    Time_ToParts(stamp, &time);
    if (!Time_IsValid(&time)) {
        return own_error(error);
    }
    if (to - from > count) {
        return PANOS_BUFFER_ERROR(FACILITY_TIME);
    }
    writer(whole, &time);
    String_ExtractCC(whole, sizeof whole, from, to, text, count);
    *length = to - from;
    return 0;
}

/* Acorn: 01434 */
result_t TimeAndDate_StandardTimeOfBinaryTime(char *text, uint32_t count, uint32_t *length,
                                              const struct time_stamp *stamp)
{
    return give_text(text, count, length, stamp, TIME_BAD_STAMP, Time_WriteStandard, 0,
                     STANDARD_LENGTH);
}

/* Acorn: 01456 */
result_t TimeAndDate_TextualTimeOfBinaryTime(char *text, uint32_t count, uint32_t *length,
                                             const struct time_stamp *stamp)
{
    return give_text(text, count, length, stamp, TIME_BAD_STAMP, Time_WriteTextual, 0,
                     TEXTUAL_LENGTH);
}

/* Gives a part of the time now. */
static result_t give_now(char *text, uint32_t count, uint32_t *length, time_writer_t writer,
                         uint32_t from, uint32_t to)
{
    struct time_stamp stamp;

    Machine_ReadClock(&stamp);
    return give_text(text, count, length, &stamp, TIME_NOT_SET, writer, from, to);
}

/* The time now, as "1985-02-17 11:23:12.14". Acorn: 01478 */
result_t TimeAndDate_StandardTime(char *text, uint32_t count, uint32_t *length)
{
    return give_now(text, count, length, Time_WriteStandard, 0, STANDARD_LENGTH);
}

/* The time now, as "20:54:19". Acorn: 014AB */
result_t TimeAndDate_Time(char *text, uint32_t count, uint32_t *length)
{
    return give_now(text, count, length, Time_WriteTextual, TIME_START, TEXTUAL_LENGTH);
}

/* The date now, as "16 May 84". Acorn: 014E0 */
result_t TimeAndDate_Date(char *text, uint32_t count, uint32_t *length)
{
    return give_now(text, count, length, Time_WriteTextual, 0, DATE_LENGTH);
}

/* The time and date now, as "16 May 84 20:54:19". Acorn: 01513 */
result_t TimeAndDate_TimeAndDate(char *text, uint32_t count, uint32_t *length)
{
    return give_now(text, count, length, Time_WriteTextual, 0, TEXTUAL_LENGTH);
}
