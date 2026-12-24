/* What the files of TimeAndDate share. */
#ifndef TIME_PRIVATE_H
#define TIME_PRIVATE_H

#include "machine.h"

/* A time in parts. */
struct time {
    uint32_t year; /* from 1900, so 85 for 1985 and 126 for 2026 */
    uint32_t month;
    uint32_t day;
    uint32_t hour;
    uint32_t minute;
    uint32_t second;
    uint32_t hundredth;
};

/* Room for either kind of text, and a zero byte. */
enum {
    TIME_TEXT_SIZE = 23,
};

/* Puts a time in an array of TIME_TEXT_SIZE characters. */
typedef void (*time_writer_t)(char *text, const struct time *time);

/* time_parts.c. The names are ours. */
bool Time_IsValid(const struct time *time);
uint32_t Time_FullYear(uint32_t year);
void Time_ToParts(const struct time_stamp *stamp, struct time *time);
void Time_FromParts(const struct time *time, struct time_stamp *stamp);

/* time_text.c. The names are ours. */
void Time_WriteStandard(char *text, const struct time *time);
void Time_WriteTextual(char *text, const struct time *time);
bool Time_ReadStandard(const char *text, uint32_t count, struct time *time);
bool Time_ReadTextual(const char *text, uint32_t count, struct time *time);

#endif
