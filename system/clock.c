/* The clock. The machine's own is read once, at the start, and its ticks go on from there. */
#include "../hardware/hardware.h"
#include "../panos/machine.h"
#include "../tests/script.h"
#include "system.h"

/* What Panos's clock would have held when the timer was at 0. */
static uint64_t clock_base;

void Machine_ReadClock(struct time_stamp *stamp)
{
    if (script && script->read_clock) {
        script->read_clock(stamp);
        return;
    }

    uint64_t now = clock_base + hardware_ticks();
    stamp->low = (uint32_t)now;
    stamp->high = (uint32_t)(now >> 32) & 0xFF; /* the BBC Micro's clock has 5 bytes */
}

void Machine_SetClock(const struct time_stamp *stamp)
{
    if (script && script->set_clock) {
        script->set_clock(stamp);
        return;
    }
    clock_base = ((uint64_t)stamp->high << 32 | stamp->low) - hardware_ticks();
}

/* Sets Panos's clock. If the machine's makes no sense, Panos's isn't set. */
void clock_start(void)
{
    struct date date;
    struct time_stamp stamp;

    hardware_read_date(&date);
    if (TimeAndDate_BinaryTimeOfParts(&stamp, date.year, date.month, date.day, date.hour,
                                      date.minute, date.second, 0) >= 0) {
        Machine_SetClock(&stamp);
    }
}
