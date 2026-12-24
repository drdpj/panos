/* Notes on the Pi's headphone socket. A part of the chip that makes pulses is connected to it. The
   Pi Zero has no such socket. This hasn't been heard yet, as QEMU doesn't have that part either. */
#include "pi.h"

enum {
    CONTROL = SOUND + 0x00,
    CYCLE_1 = SOUND + 0x10, /* how long each pulse and the gap after it are, for one ear */
    PULSE_1 = SOUND + 0x14,
    CYCLE_2 = SOUND + 0x20,
    PULSE_2 = SOUND + 0x24,
    BOTH_ON = 0x8181, /* and in one piece, not spread out */
};

/* The clock for it. Every write needs the password. */
enum {
    CLOCK_CONTROL = CLOCKS + 0xA0,
    CLOCK_DIVISOR = CLOCKS + 0xA4,
    CLOCK_PASSWORD = 0x5A000000,
    CLOCK_CRYSTAL = 0x01, /* 19.2 million cycles a second */
    CLOCK_ON = 0x10,
    CLOCK_BUSY = 0x80,
    CLOCK_SPEED = 960000, /* what is wanted */
    DIVISOR = 19200000 / CLOCK_SPEED,
    LONGEST_WAIT = 1000,
};

enum {
    QUIETNESS = 8, /* a pulse of half a cycle would be as loud as it goes */
};

static void start(void)
{
    enum {
        RIGHT_PIN = 40,
        LEFT_PIN = 41, /* on a Pi 3 */
        LEFT_PIN_BEFORE = 45,
        PROCESSOR_OF_PI_3 = 0xD03,
    };

    uintptr_t processor;

#ifdef __aarch64__
    __asm__("mrs %0, midr_el1" : "=r"(processor));
#else
    __asm__("mrc p15, 0, %0, c0, c0, 0" : "=r"(processor));
#endif
    const uint32_t left =
        (processor >> 4 & 0xFFF) == PROCESSOR_OF_PI_3 ? LEFT_PIN : LEFT_PIN_BEFORE;

    pins_set(RIGHT_PIN, RIGHT_PIN, PIN_0);
    pins_set(left, left, PIN_0);
    pi_write(CONTROL, 0);
    pi_write(CLOCK_CONTROL, CLOCK_PASSWORD | CLOCK_CRYSTAL);
    (void)timer_wait(CLOCK_CONTROL, CLOCK_BUSY, false, LONGEST_WAIT);
    pi_write(CLOCK_DIVISOR, CLOCK_PASSWORD | DIVISOR << 12);
    pi_write(CLOCK_CONTROL, CLOCK_PASSWORD | CLOCK_CRYSTAL | CLOCK_ON);
}

void hardware_play(uint32_t frequency)
{
    static bool was_tried;
    static bool is_there;

    if (!was_tried) {
        was_tried = true;
        is_there = exception_try(CONTROL);
        if (is_there) {
            start();
        }
    }
    if (!is_there) {
        return;
    }
    if (frequency == 0) {
        pi_write(CONTROL, 0);
        return;
    }
    const uint32_t cycle = CLOCK_SPEED / frequency;

    pi_write(CYCLE_1, cycle);
    pi_write(PULSE_1, cycle / QUIETNESS);
    pi_write(CYCLE_2, cycle);
    pi_write(PULSE_2, cycle / QUIETNESS);
    pi_write(CONTROL, BOTH_ON);
}
