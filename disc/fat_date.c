/* FAT: the dates of files. Panos keeps a date in a file's load and execution addresses:
     load     FFFFFFhh, where hh is the highest byte of the time stamp
     execute  the other four bytes
   FAT has years from 1980, and seconds in pairs. */
#include "../panos/time_private.h"
#include "fat_private.h"

enum {
    FIRST_FAT_YEAR = 80,           /* from 1900 */
    FIRST_FAT_DATE = (1 << 5) | 1, /* 1 January 1980, for files without a date */
};

static const uint32_t DATED_LOAD = 0xFFFFFF00u;

/* Is there a date in a file's addresses? The next 12 bits can be a type, which is lost. */
static bool has_date(const struct file *file)
{
    return file->load >> 20 == 0xFFF;
}

void fat_date_get(const uint8_t *slot, struct file *file)
{
    uint32_t date = bytes_get(slot + SLOT_DATE, 2);
    uint32_t clock = bytes_get(slot + SLOT_TIME, 2);
    const struct time time = {
        .year = FIRST_FAT_YEAR + (date >> 9),
        .month = date >> 5 & 15,
        .day = date & 31,
        .hour = clock >> 11,
        .minute = clock >> 5 & 63,
        .second = (clock & 31) * 2,
    };
    struct time_stamp stamp = {0, 0};

    if (Time_IsValid(&time)) {
        Time_FromParts(&time, &stamp);
    }
    file->load = DATED_LOAD | (stamp.high & 0xFF);
    file->execute = stamp.low;
}

void fat_date_put(uint8_t *slot, const struct file *file)
{
    const struct time_stamp stamp = {.low = file->execute, .high = file->load & 0xFF};
    struct time time;
    uint32_t date = FIRST_FAT_DATE;
    uint32_t clock = 0;

    Time_ToParts(&stamp, &time);
    if (has_date(file) && Time_IsValid(&time) && time.year >= FIRST_FAT_YEAR) {
        date = (time.year - FIRST_FAT_YEAR) << 9 | time.month << 5 | time.day;
        clock = time.hour << 11 | time.minute << 5 | (time.second / 2);
    }
    bytes_put(slot + SLOT_DATE, 2, date);
    bytes_put(slot + SLOT_TIME, 2, clock);
    bytes_put(slot + SLOT_USED_DATE, 2, date);
}
