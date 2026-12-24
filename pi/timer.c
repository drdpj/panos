/* The Pi's timer, which counts microseconds, and its interrupt. */
#include "pi.h"

/* Registers. */
enum {
    TIMER_STATUS = TIMER + 0x00,
    TIMER_COUNT = TIMER + 0x04,
    TIMER_NEXT = TIMER + 0x10, /* the second of four times to wait for. The first and third aren't
                                  for the processor */
    INTERRUPTS_ALLOW = INTERRUPTS + 0x10,
    TIMER_BIT = 1u << 1, /* in the status, and in the last of these */
};

enum {
    TICK = 1000000 / HARDWARE_TICKS_IN_SECOND,
};

static volatile uint32_t ticks;
static uint32_t next;

uint32_t hardware_ticks(void)
{
    return ticks;
}

uint32_t timer_now(void)
{
    return pi_read(TIMER_COUNT);
}

void timer_delay(uint32_t microseconds)
{
    const uint32_t start = timer_now();

    while (timer_now() - start <= microseconds) {
    }
}

bool timer_wait(uint32_t offset, uint32_t bits, bool are_set, uint32_t microseconds)
{
    const uint32_t start = timer_now();
    const uint32_t wanted = are_set ? bits : 0;

    while ((pi_read(offset) & bits) != wanted) {
        if (timer_now() - start > microseconds) {
            return (pi_read(offset) & bits) == wanted;
        }
    }
    return true;
}

/* The timer only looks for the very moment. If that has gone before it is told, it would wait for
   more than an hour. So this makes sure that it hasn't, and otherwise counts from now. */
static void set_next(void)
{
    next += TICK;
    pi_write(TIMER_NEXT, next);
    while ((int32_t)(next - timer_now()) <= 0 && (pi_read(TIMER_STATUS) & TIMER_BIT) == 0) {
        next = timer_now() + TICK;
        pi_write(TIMER_NEXT, next);
    }
}

void timer_interrupt(void)
{
    if ((pi_read(TIMER_STATUS) & TIMER_BIT) == 0) {
        return;
    }
    pi_write(TIMER_STATUS, TIMER_BIT);
    set_next();
    ticks++;
    serial_tick();
    keyboard_tick();
    system_tick();
    picture_tick();
}

void timer_start(void)
{
    next = timer_now();
    set_next();
    pi_write(TIMER_STATUS, TIMER_BIT);
    pi_write(INTERRUPTS_ALLOW, TIMER_BIT);
}
