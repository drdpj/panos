/* The BBC Micro's sound: four channels, each with a few notes waiting. The machine here can make
   only one note at a time, so it plays the first channel that has one.

   DIFFERENT: channel 0, which makes noise, is silent but takes its time. An envelope is only a loud
   note, and channels don't wait for each other. */
#include "io_sound.h"
#include "../hardware/hardware.h"

enum {
    CHANNEL_COUNT = 4,
    WAITING_COUNT = 4,
    TICKS_FOR_DURATION = 5, /* it is in twentieths of a second */
    FOR_EVER = 255,
    OCTAVE = 48,   /* steps of pitch, of which there are 4 in a semitone */
    FLUSH = 0x10,  /* in a channel: forget the notes that are waiting */
    HOLD = 0x2000, /* the same: this isn't a note, but lets the last one fade */
    BELL_CHANNEL = 3,
    BELL_PITCH = 101,
    BELL_DURATION = 7,
};

struct note {
    bool is_heard;
    uint8_t pitch;
    uint8_t duration;
};

struct channel {
    struct note waiting[WAITING_COUNT];
    uint32_t count;
    struct note current;
    uint32_t ticks_left; /* of the current note, or 0 if there is none */
};

/* The clock's interrupt changes these too. */
static struct channel channels[CHANNEL_COUNT];

/* The pitches from 0 to 47, in sixteenths of a cycle a second. 89 is the A of 440. */
static const uint16_t frequencies[OCTAVE] = {
    1947, 1976, 2004, 2033, 2063, 2093, 2123, 2154, 2186, 2217, 2250, 2282, 2316, 2349, 2383, 2418,
    2453, 2489, 2525, 2562, 2599, 2637, 2675, 2714, 2754, 2794, 2834, 2876, 2918, 2960, 3003, 3047,
    3091, 3136, 3182, 3228, 3275, 3322, 3371, 3420, 3470, 3520, 3571, 3623, 3676, 3729, 3784, 3839,
};

static uint32_t frequency_of(uint8_t pitch)
{
    return ((uint32_t)frequencies[pitch % OCTAVE] << (pitch / OCTAVE)) / 16;
}

/* Starts the note that has waited longest. */
static void start_next(struct channel *channel)
{
    channel->current = channel->waiting[0];
    channel->ticks_left = (uint32_t)channel->current.duration * TICKS_FOR_DURATION;
    channel->count--;
    for (uint32_t i = 0; i < channel->count; i++) {
        channel->waiting[i] = channel->waiting[i + 1];
    }
}

static void advance(struct channel *channel)
{
    if (channel->ticks_left > 0 && channel->current.duration != FOR_EVER) {
        channel->ticks_left--;
    }
    /* A note that lasts for ever does so until there is another. */
    if (channel->count > 0 && (channel->ticks_left == 0 || channel->current.duration == FOR_EVER)) {
        start_next(channel);
    }
}

void io_sound_tick(void)
{
    static uint32_t playing;
    uint32_t frequency = 0;

    for (uint32_t i = CHANNEL_COUNT - 1; i > 0; i--) {
        const struct channel *channel = &channels[i];

        advance(&channels[i]);
        if (channel->ticks_left > 0 && channel->current.is_heard) {
            frequency = frequency_of(channel->current.pitch);
        }
    }
    advance(&channels[0]);
    if (frequency != playing) {
        playing = frequency;
        hardware_play(frequency);
    }
}

void io_sound_flush(uint32_t number)
{
    hardware_hold_interrupts();
    channels[number % CHANNEL_COUNT].count = 0;
    channels[number % CHANNEL_COUNT].ticks_left = 0;
    hardware_allow_interrupts();
}

uint32_t io_sound_room(uint32_t number)
{
    return WAITING_COUNT - channels[number % CHANNEL_COUNT].count;
}

static void add(uint32_t number, struct note note)
{
    struct channel *channel = &channels[number];

    hardware_hold_interrupts();
    if (channel->count < WAITING_COUNT) {
        channel->waiting[channel->count] = note;
        channel->count++;
    }
    hardware_allow_interrupts();
}

static uint32_t read_word(const uint8_t *block)
{
    return (uint32_t)block[0] | (uint32_t)block[1] << 8;
}

/* If there is no room, this waits, as the BBC Micro does. */
void io_sound(const uint8_t *block)
{
    const uint32_t control = read_word(block);
    const uint32_t number = control % CHANNEL_COUNT;
    const struct note note = {
        .is_heard = read_word(block + 2) != 0 && (control & HOLD) == 0,
        .pitch = block[4],
        .duration = block[6],
    };

    if ((control & FLUSH) != 0) {
        io_sound_flush(number);
    }
    while (io_sound_room(number) == 0) {
        hardware_wait();
    }
    add(number, note);
}

/* VDU 7. If there is no room it isn't heard. */
void io_sound_bell(void)
{
    const struct note note = {
        .is_heard = true,
        .pitch = BELL_PITCH,
        .duration = BELL_DURATION,
    };

    add(BELL_CHANNEL, note);
}
