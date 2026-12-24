/* TimeAndDate: times as text. From Panos 1.40, module 7. There are two kinds:
     standard  "1985-02-17 11:23:12.14"
     textual   "16 May 84 20:54:19" */
#include "time_private.h"

enum {
    STANDARD_LENGTH = 22,
    TEXTUAL_LENGTH = 18,
    MONTH_LETTERS = 3,
    MONTHS = 12,
    FIRST_CENTURY = 19,
};

static const char month_names[] = "JanFebMarAprMayJunJulAugSepOctNovDec";

/* ---- Writing ---- */

/* Writes the last two digits of a number. Acorn: 00BE0 */
static void put_two(char *text, uint32_t at, uint32_t number)
{
    text[at] = (char)('0' + (number / 10 % 10));
    text[at + 1] = (char)('0' + (number % 10));
}

/* The numbers are written over an example, which has everything between them.
   DIFFERENT: the original always writes 19 for the century. Acorn: 01289 */
void Time_WriteStandard(char *text, const struct time *time)
{
    String_CopySC("1985-02-17 11:23:12.14", text, TIME_TEXT_SIZE);
    put_two(text, 0, FIRST_CENTURY + (time->year / 100));
    put_two(text, 2, time->year);
    put_two(text, 5, time->month);
    put_two(text, 8, time->day);
    put_two(text, 11, time->hour);
    put_two(text, 14, time->minute);
    put_two(text, 17, time->second);
    put_two(text, 20, time->hundredth);
}

/* Acorn: 0133C, 01308 */
void Time_WriteTextual(char *text, const struct time *time)
{
    const char *month = month_names + ((time->month - 1) * MONTH_LETTERS);

    String_CopySC("16 May 84 20:54:19", text, TIME_TEXT_SIZE);
    put_two(text, 0, time->day);
    for (int i = 0; i < MONTH_LETTERS; i++) {
        text[3 + i] = month[i];
    }
    put_two(text, 7, time->year);
    put_two(text, 10, time->hour);
    put_two(text, 13, time->minute);
    put_two(text, 16, time->second);
}

/* ---- Reading ---- */

/* Reads two digits. Returns false if they aren't digits. Acorn: 00C1E */
static bool get_two(const char *text, uint32_t at, uint32_t *number)
{
    uint32_t tens = (uint32_t)(uint8_t)text[at] - '0';
    uint32_t ones = (uint32_t)(uint8_t)text[at + 1] - '0';

    if (tens > 9 || ones > 9) {
        return false;
    }
    *number = (tens * 10) + ones;
    return true;
}

static uint8_t capital(char c)
{
    return (uint8_t)(c >= 'a' && c <= 'z' ? c - 'a' + 'A' : c);
}

/* Reads the first three letters of a month, in capitals or not. Acorn: 01148 */
static bool get_month(const char *text, uint32_t at, uint32_t *month)
{
    for (uint32_t i = 0; i < MONTHS; i++) {
        const char *name = month_names + (i * MONTH_LETTERS);

        if (capital(text[at]) == capital(name[0]) && capital(text[at + 1]) == capital(name[1]) &&
            capital(text[at + 2]) == capital(name[2])) {
            *month = i + 1;
            return true;
        }
    }
    return false;
}

/* Reads a standard time. Returns false if it isn't one. What is between the numbers, or after them,
   isn't checked.
   DIFFERENT: the original doesn't allow the century to be 20. Acorn: part of 01036 */
bool Time_ReadStandard(const char *text, uint32_t count, struct time *time)
{
    uint32_t century;

    if (String_LengthC(text, count) < STANDARD_LENGTH || !get_two(text, 0, &century) ||
        !get_two(text, 2, &time->year) || !get_two(text, 5, &time->month) ||
        !get_two(text, 8, &time->day) || !get_two(text, 11, &time->hour) ||
        !get_two(text, 14, &time->minute) || !get_two(text, 17, &time->second) ||
        !get_two(text, 20, &time->hundredth)) {
        return false;
    }
    if (century < FIRST_CENTURY || century > FIRST_CENTURY + 1) {
        return false;
    }
    time->year += (century - FIRST_CENTURY) * 100;
    return Time_IsValid(time);
}

/* The same for a textual time. Time_FullYear says which years its two digits mean. Acorn: part of
 * 011C2 */
bool Time_ReadTextual(const char *text, uint32_t count, struct time *time)
{
    time->hundredth = 0;
    if (String_LengthC(text, count) < TEXTUAL_LENGTH || !get_two(text, 0, &time->day) ||
        !get_month(text, 3, &time->month) || !get_two(text, 7, &time->year) ||
        !get_two(text, 10, &time->hour) || !get_two(text, 13, &time->minute) ||
        !get_two(text, 16, &time->second)) {
        return false;
    }
    time->year = Time_FullYear(time->year);
    return Time_IsValid(time);
}
