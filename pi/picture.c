/* A picture on the Pi's screen, with 256 colours. The graphics chip makes it as large as the
   television or monitor allows. */
#include "pi.h"

/* What to ask the graphics chip for. */
enum {
    ALLOCATE = 0x40001,
    GET_ROW_SIZE = 0x40008,
    SET_SHOWN_SIZE = 0x48003,
    SET_SIZE = 0x48004,
    SET_BITS = 0x48005,
    SET_PLACE = 0x48009,
    SET_COLOURS = 0x4800B,
};

enum {
    COLOURS = 256,
    PAGE = 4096,
};

static const uint32_t MEMORY_ONLY = 0x3FFFFFFFu; /* without what makes it an address on the bus */

static uint32_t colours[COLOURS];
static volatile bool are_changed;

/* Asks for a picture. Returns null if it can't have the one that is wanted. */
static uint8_t *ask_for_picture(void)
{
    uint32_t size[] = {HARDWARE_PICTURE_WIDTH, HARDWARE_PICTURE_HEIGHT};
    uint32_t place[] = {0, 0};
    uint32_t bits = 8;
    uint32_t memory[] = {PAGE, 0}; /* the answer is where it is, and how many bytes */
    uint32_t row_size = 0;

    if (!mailbox_ask(SET_SHOWN_SIZE, size, 2) || !mailbox_ask(SET_SIZE, size, 2) ||
        !mailbox_ask(SET_BITS, &bits, 1) || !mailbox_ask(SET_PLACE, place, 2) ||
        !mailbox_ask(ALLOCATE, memory, 2) || !mailbox_ask(GET_ROW_SIZE, &row_size, 1)) {
        return 0;
    }
    if (size[0] != HARDWARE_PICTURE_WIDTH || size[1] != HARDWARE_PICTURE_HEIGHT || bits != 8 ||
        row_size != HARDWARE_PICTURE_WIDTH || memory[0] == 0) {
        return 0;
    }
    const uintptr_t address = memory[0] & MEMORY_ONLY;
    memory_share(address, memory[1]);
    return (uint8_t *)address;
}

/* The first call must come before any colours are set. */
uint8_t *hardware_picture(void)
{
    static bool was_asked_for;
    static uint8_t *picture;

    if (!was_asked_for) {
        was_asked_for = true;
        hardware_hold_interrupts(); /* one of them could ask for something too */
        picture = ask_for_picture();
        hardware_allow_interrupts();
    }
    return picture;
}

/* Many colours are often set at once, so they are only sent at the next tick. */
void hardware_set_colour(uint8_t number, uint8_t red, uint8_t green, uint8_t blue)
{
    colours[number] = 0xFF000000u | (uint32_t)blue << 16 | (uint32_t)green << 8 | red;
    are_changed = true;
}

/* An interrupt calls this. By then nothing else asks the graphics chip for anything. */
void picture_tick(void)
{
    uint32_t words[2 + COLOURS] = {0, COLOURS};

    if (!are_changed) {
        return;
    }
    are_changed = false;
    for (uint32_t i = 0; i < COLOURS; i++) {
        words[2 + i] = colours[i];
    }
    (void)mailbox_ask(SET_COLOURS, words, 2 + COLOURS);
}
