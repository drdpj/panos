/* Notes on the PC's speaker. Channel 2 of the timer makes them. */
#include "pc.h"

enum {
    TIMER_CLOCK = 1193182, /* cycles in a second */
    TIMER_CHANNEL_2 = 0x42,
    TIMER_CONTROL = 0x43,
    SPEAKER = 0x61,
    SPEAKER_ON = 0x03,
};

void hardware_play(uint32_t frequency)
{
    if (frequency == 0) {
        outb(SPEAKER, (uint8_t)(inb(SPEAKER) & ~SPEAKER_ON));
        return;
    }
    const uint32_t divisor = TIMER_CLOCK / frequency;

    outb(TIMER_CONTROL, 0xB6); /* channel 2, both bytes, square wave */
    outb(TIMER_CHANNEL_2, (uint8_t)divisor);
    outb(TIMER_CHANNEL_2, (uint8_t)(divisor >> 8));
    outb(SPEAKER, inb(SPEAKER) | SPEAKER_ON);
}
