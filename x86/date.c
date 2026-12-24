/* The PC's clock, which goes on when the PC is off. */
#include "pc.h"

enum {
    CLOCK_REGISTER = 0x70,
    CLOCK_DATA = 0x71,
};

/* The registers of the PC's clock. */
enum {
    SECOND = 0,
    MINUTE = 2,
    HOUR = 4,
    DAY = 7,
    MONTH = 8,
    YEAR = 9,
    STATUS_A = 10,
    STATUS_B = 11,
    CENTURY = 0x32,
    UPDATING = 0x80, /* in STATUS_A: the others may be changing */
    TWENTY_FOUR_HOURS = 2,
    BINARY = 4,       /* both in STATUS_B */
    AFTERNOON = 0x80, /* in HOUR, if the clock counts 12 hours */
};

static uint8_t read_register(uint8_t number)
{
    outb(CLOCK_REGISTER, number);
    return inb(CLOCK_DATA);
}

/* Most PCs keep each number as two decimal digits, with four bits for each. */
static uint32_t read_number(uint8_t number)
{
    uint8_t value = read_register(number);

    if ((read_register(STATUS_B) & BINARY) != 0) {
        return value;
    }
    return ((uint32_t)(value >> 4) * 10) + (value & 15u);
}

static uint32_t read_hour(void)
{
    if ((read_register(STATUS_B) & TWENTY_FOUR_HOURS) != 0) {
        return read_number(HOUR);
    }

    /* 12 comes before 1, both at night and in the afternoon. */
    bool afternoon = (read_register(HOUR) & AFTERNOON) != 0;
    uint32_t hour = read_number(HOUR);
    if (afternoon) {
        hour = (read_register(STATUS_B) & BINARY) != 0 ? hour - AFTERNOON : hour - 80;
    }
    return (hour % 12) + (afternoon ? 12 : 0);
}

/* The year from 1900. */
static uint32_t read_year(void)
{
    uint32_t century = read_number(CENTURY);

    if (century < 19) {
        century = 20; /* this PC doesn't keep it */
    }
    return ((century - 19) * 100) + read_number(YEAR);
}

/* After it says that it isn't updating, there are 244 microseconds to read the clock in. An
   interrupt could take longer, so none may happen. */
void hardware_read_date(struct date *date)
{
    hardware_hold_interrupts();
    while ((read_register(STATUS_A) & UPDATING) != 0) {
    }
    date->year = read_year();
    date->month = read_number(MONTH);
    date->day = read_number(DAY);
    date->hour = read_hour();
    date->minute = read_number(MINUTE);
    date->second = read_number(SECOND);
    hardware_allow_interrupts();
}
