/* TimeAndDate: the clock (time_and_date.c, time_signal.c). */
#ifndef TIME_AND_DATE_H
#define TIME_AND_DATE_H

#include "panos.h"

/* A time: hundredths of a second since the start of 1900. */
struct time_stamp {
    uint32_t low;
    uint32_t high;
};

bool TimeAndDate_IsSet(void);
result_t TimeAndDate_BinaryTime(struct time_stamp *stamp);
result_t TimeAndDate_SetBinaryTime(const struct time_stamp *stamp);
result_t TimeAndDate_BinaryTimeOfParts(struct time_stamp *stamp, uint32_t year, uint32_t month,
                                       uint32_t day, uint32_t hour, uint32_t minute,
                                       uint32_t second, uint32_t hundredth);
result_t TimeAndDate_BinaryTimeOfStandardTime(struct time_stamp *stamp, const char *text,
                                              uint32_t count);
result_t TimeAndDate_BinaryTimeOfTextualTime(struct time_stamp *stamp, const char *text,
                                             uint32_t count);
result_t TimeAndDate_StandardTimeOfBinaryTime(char *text, uint32_t count, uint32_t *length,
                                              const struct time_stamp *stamp);
result_t TimeAndDate_TextualTimeOfBinaryTime(char *text, uint32_t count, uint32_t *length,
                                             const struct time_stamp *stamp);
result_t TimeAndDate_StandardTime(char *text, uint32_t count, uint32_t *length);
result_t TimeAndDate_Time(char *text, uint32_t count, uint32_t *length);
result_t TimeAndDate_Date(char *text, uint32_t count, uint32_t *length);
result_t TimeAndDate_TimeAndDate(char *text, uint32_t count, uint32_t *length);

/* The same, but an error is signalled and not returned. */
void TimeAndDate_XBinaryTime(struct time_stamp *stamp);
void TimeAndDate_XSetBinaryTime(const struct time_stamp *stamp);
void TimeAndDate_XBinaryTimeOfStandardTime(struct time_stamp *stamp, const char *text,
                                           uint32_t count);
void TimeAndDate_XBinaryTimeOfTextualTime(struct time_stamp *stamp, const char *text,
                                          uint32_t count);
uint32_t TimeAndDate_XStandardTimeOfBinaryTime(char *text, uint32_t count,
                                               const struct time_stamp *stamp);
uint32_t TimeAndDate_XTextualTimeOfBinaryTime(char *text, uint32_t count,
                                              const struct time_stamp *stamp);
uint32_t TimeAndDate_XTime(char *text, uint32_t count);
uint32_t TimeAndDate_XStandardTime(char *text, uint32_t count);
uint32_t TimeAndDate_XDate(char *text, uint32_t count);
uint32_t TimeAndDate_XTimeAndDate(char *text, uint32_t count);

#endif
