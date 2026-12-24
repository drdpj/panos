/* TimeAndDate: time stamps to and from years, months and so on. From Panos 1.40, module 7.

   A time stamp counts hundredths of a second from the start of 1900. A day has 8,640,000 of them,
   which is 33,750 times 256. So with the lowest byte left out, both the whole stamp and a day fit
   in 32 bits, and the original divides one by the other. */
#include "time_private.h"

enum {
    UNITS_IN_DAY = 33750, /* each is 256 hundredths of a second */
    HUNDREDTHS = 100,     /* in a second */
    DAYS_IN_YEAR = 365,
    DAYS_IN_FOUR_YEARS = 1461,
    DAYS_BEFORE_1904 = 1460, /* 1900 wasn't a leap year */
    FEBRUARY = 2,
    MONTHS = 12,
    FIRST_YEAR = 10, /* years count from 1900 */
    LAST_YEAR = 199,
    FIRST_YEAR_OF_1900S = 80, /* if it has two digits */
    LEAP_DAY = 60,            /* 29 February is the 60th day of its year */
};

/* How many days come before each month, and then how many there are in all. */
static const uint32_t days_before[MONTHS + 1] = {
    0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334, 365,
};

static bool is_leap(uint32_t year)
{
    return year % 4 == 0;
}

/* Could this be a time? The year can be 1910 to 2099.
   DIFFERENT: the original allows no year after 1999. patches/year2000.s makes it do the same as
   this. 2100 isn't allowed, as it won't be a leap year.
   FAULT: day 0 is allowed. Acorn: 00C75 */
bool Time_IsValid(const struct time *time)
{
    if (time->year < FIRST_YEAR || time->year > LAST_YEAR || time->month < 1 ||
        time->month > MONTHS) {
        return false;
    }

    uint32_t days = days_before[time->month] - days_before[time->month - 1];
    if (time->month == FEBRUARY && is_leap(time->year)) {
        days++;
    }
    return time->day <= days && time->hour < 24 && time->minute < 60 && time->second < 60 &&
           time->hundredth < HUNDREDTHS;
}

/* Finds the century of a year that has two digits. 80 to 99 are 19xx, and 00 to 79 are 20xx.
   DIFFERENT: for the original they are all 19xx. */
uint32_t Time_FullYear(uint32_t year)
{
    return year < FIRST_YEAR_OF_1900S ? year + 100 : year;
}

/* Works out the month and day from the day of the year, which starts at 1. */
static void set_month(struct time *time, uint32_t day, bool leap)
{
    if (leap && day == LEAP_DAY) {
        time->month = FEBRUARY;
        time->day = 29;
        return;
    }
    if (leap && day > LEAP_DAY) {
        day--;
    }
    time->month = 1;
    while (days_before[time->month] < day) {
        time->month++;
    }
    time->day = day - days_before[time->month - 1];
}

/* Works out the date from the number of days since the start of 1900. */
static void set_date(struct time *time, uint32_t days)
{
    if (days < DAYS_BEFORE_1904) {
        time->year = days / DAYS_IN_YEAR;
        set_month(time, (days % DAYS_IN_YEAR) + 1, false);
        return;
    }

    /* From 1904, every four years begin with a leap year. */
    days -= DAYS_BEFORE_1904;
    time->year = 4 + (days / DAYS_IN_FOUR_YEARS * 4);
    days %= DAYS_IN_FOUR_YEARS;
    if (days <= DAYS_IN_YEAR) {
        set_month(time, days + 1, true);
        return;
    }
    days -= DAYS_IN_YEAR + 1;
    time->year += 1 + (days / DAYS_IN_YEAR);
    set_month(time, (days % DAYS_IN_YEAR) + 1, false);
}

/* Acorn: 00D97 */
void Time_ToParts(const struct time_stamp *stamp, struct time *time)
{
    uint32_t units = (stamp->high << 24) + (stamp->low >> 8);
    uint32_t seconds = ((units % UNITS_IN_DAY << 8) + (stamp->low & 0xFF)) / HUNDREDTHS;

    time->hour = seconds / 60 / 60;
    time->minute = seconds / 60 % 60;
    time->second = seconds % 60;
    /* The low digits of the whole stamp: 2 to the power of 32 ends with 96. */
    time->hundredth = ((stamp->high % 100 * 96) + (stamp->low % 100)) % 100;
    set_date(time, units / UNITS_IN_DAY);
}

/* Acorn: 00F55 */
void Time_FromParts(const struct time *time, struct time_stamp *stamp)
{
    uint32_t days = (time->year * DAYS_IN_YEAR) + (time->year / 4) + days_before[time->month - 1] +
                    time->day - 1;
    uint32_t seconds = (((time->hour * 60) + time->minute) * 60) + time->second;
    uint32_t hundredths = (seconds * HUNDREDTHS) + time->hundredth;

    if (time->month <= FEBRUARY && is_leap(time->year) && time->year != 0) {
        days--; /* the leap day of this year is still to come */
    }

    uint32_t units = (days * UNITS_IN_DAY) + (hundredths >> 8);
    stamp->high = units >> 24;
    stamp->low = (units << 8) + (hundredths & 0xFF);
}
