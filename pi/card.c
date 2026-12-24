/* The Pi's memory card. The processor moves the data itself, a word at a time, and waits for the
   card without interrupts. */
#include "../disc/blocks.h"
#include "pi.h"

/* Registers. */
enum {
    BLOCKS = CARD + 0x04, /* how many, and the size of each */
    ARGUMENT = CARD + 0x08,
    COMMAND = CARD + 0x0C,
    ANSWER = CARD + 0x10, /* and three more */
    DATA = CARD + 0x20,
    STATUS = CARD + 0x24,
    CONTROL_0 = CARD + 0x28,
    CONTROL_1 = CARD + 0x2C,
    HAPPENED = CARD + 0x30,
    HAPPENED_MASK = CARD + 0x34,
};

/* Bits of those. */
enum {
    COMMAND_BUSY = 0x01, /* in STATUS */
    DATA_BUSY = 0x02,
    FOUR_WIRES = 0x02,    /* in CONTROL_0 */
    CLOCK_ALLOWED = 0x01, /* in CONTROL_1 */
    CLOCK_STEADY = 0x02,
    CLOCK_ON = 0x04,
    LONGEST_TIME = 0xE0000,
    RESET_ALL = 1 << 24,
    RESET_BUSY = 3 << 25,
    COMMAND_DONE = 0x01, /* in HAPPENED */
    DATA_DONE = 0x02,
    CAN_WRITE = 0x10,
    CAN_READ = 0x20,
    ANY_ERROR = 0x8000,
};

/* What a command has beside its number. */
enum {
    NUMBER_SHIFT = 24,
    LONG_ANSWER = 1 << 16,
    SHORT_ANSWER = 2 << 16,
    BUSY_ANSWER = 3 << 16,
    CHECKED = 3 << 19,
    HAS_DATA = 1 << 21,
    TO_US = 1 << 4,
    SEVERAL = 0x26, /* blocks, and then command 12 by itself */
};

enum {
    GO_IDLE = 0,
    ALL_SEND_IDENTITY = 2 << NUMBER_SHIFT | LONG_ANSWER,
    SEND_ADDRESS = 3 << NUMBER_SHIFT | SHORT_ANSWER | CHECKED,
    SET_WIRES = 6 << NUMBER_SHIFT | SHORT_ANSWER | CHECKED, /* after OURS */
    SELECT = 7 << NUMBER_SHIFT | BUSY_ANSWER | CHECKED,
    CHECK_VOLTAGE = 8 << NUMBER_SHIFT | SHORT_ANSWER | CHECKED,
    SEND_SIZE = 9 << NUMBER_SHIFT | LONG_ANSWER,
    SET_BLOCK = 16 << NUMBER_SHIFT | SHORT_ANSWER | CHECKED,
    READ_BLOCKS = 18 << NUMBER_SHIFT | SHORT_ANSWER | CHECKED | HAS_DATA | TO_US | SEVERAL,
    WRITE_BLOCKS = 25 << NUMBER_SHIFT | SHORT_ANSWER | CHECKED | HAS_DATA | SEVERAL,
    START = 41 << NUMBER_SHIFT | SHORT_ANSWER, /* the same */
    OURS = 55 << NUMBER_SHIFT | SHORT_ANSWER,  /* the next is a command that only cards have */
};

enum {
    BLOCK = BLOCK_SIZE,
    MOST_BLOCKS = 128, /* in one command */
    SLOW = 400000,     /* cycles a second, at the start */
    FAST = 25000000,
    USUAL_CLOCK = 41666666,
    CLOCK_NUMBER = 1,
    WAIT = 500000, /* microseconds */
};

static bool is_large; /* its addresses count blocks and not bytes */

/* ---- Commands ---- */

/* The register needs a moment, on a slow clock, before the next write. */
static void write_slowly(uint32_t offset, uint32_t value)
{
    pi_write(offset, value);
    timer_delay(2);
}

static bool command(uint32_t what, uint32_t argument)
{
    const uint32_t busy =
        (what & (HAS_DATA | BUSY_ANSWER)) != SHORT_ANSWER ? COMMAND_BUSY | DATA_BUSY : COMMAND_BUSY;

    if (!timer_wait(STATUS, busy, false, WAIT)) {
        return false;
    }
    write_slowly(HAPPENED, pi_read(HAPPENED));
    write_slowly(ARGUMENT, argument);
    write_slowly(COMMAND, what);
    const uint32_t start = timer_now();
    while ((pi_read(HAPPENED) & (COMMAND_DONE | ANY_ERROR)) == 0) {
        if (timer_now() - start > WAIT) {
            return false;
        }
    }
    const bool is_good = (pi_read(HAPPENED) & ANY_ERROR) == 0;
    pi_write(HAPPENED, COMMAND_DONE);
    return is_good;
}

static bool command_of_cards(uint32_t what, uint32_t argument, uint32_t card)
{
    return command(OURS, card) && command(what, argument);
}

/* After an error the controller must forget what it was doing. */
static void recover(void)
{
    pi_write(CONTROL_1, pi_read(CONTROL_1) | RESET_BUSY);
    (void)timer_wait(CONTROL_1, RESET_BUSY, false, WAIT);
    pi_write(HAPPENED, UINT32_MAX);
}

/* ---- Data ---- */

static void move_in(uint8_t *to)
{
    for (uint32_t i = 0; i < BLOCK; i += 4) {
        bytes_put(to + i, 4, pi_read(DATA));
    }
}

static void move_out(const uint8_t *from)
{
    for (uint32_t i = 0; i < BLOCK; i += 4) {
        pi_write(DATA, bytes_get(from + i, 4));
    }
}

/* Reads to "to", or writes from "from". The other is null. */
static bool transfer_some(uint32_t block, uint32_t count, uint8_t *to, const uint8_t *from)
{
    const bool is_read = to != 0;
    const uint32_t ready = is_read ? CAN_READ : CAN_WRITE;

    pi_write(BLOCKS, count << 16 | BLOCK);
    if (!command(is_read ? READ_BLOCKS : WRITE_BLOCKS, is_large ? block : block * BLOCK)) {
        return false;
    }
    for (uint32_t i = 0; i < count; i++) {
        if (!timer_wait(HAPPENED, ready, true, WAIT)) {
            return false;
        }
        write_slowly(HAPPENED, ready);
        if (to) {
            move_in(to);
            to += BLOCK;
        } else if (from) {
            move_out(from);
            from += BLOCK;
        }
    }
    const bool is_done = timer_wait(HAPPENED, DATA_DONE, true, WAIT);
    const bool is_good = is_done && (pi_read(HAPPENED) & ANY_ERROR) == 0;
    write_slowly(HAPPENED, DATA_DONE);
    return is_good;
}

static bool transfer(uint32_t block, uint32_t count, uint8_t *to, const uint8_t *from)
{
    uint32_t done = 0;

    while (done < count) {
        const uint32_t some = count - done < MOST_BLOCKS ? count - done : MOST_BLOCKS;
        const uintptr_t offset = (uintptr_t)done * BLOCK;

        if (!transfer_some(block + done, some, to ? to + offset : 0, from ? from + offset : 0)) {
            recover();
            return false;
        }
        done += some;
    }
    return true;
}

static bool card_read(struct blocks *blocks, uint32_t block, uint32_t count, uint8_t *to)
{
    (void)blocks; /* there is only one card */
    return transfer(block, count, to, 0);
}

static bool card_write(struct blocks *blocks, uint32_t block, uint32_t count, const uint8_t *from)
{
    (void)blocks;
    return transfer(block, count, 0, from);
}

/* ---- Finding it ---- */

static bool set_clock(uint32_t speed)
{
    uint32_t clock = mailbox_clock(CLOCK_NUMBER);

    clock = clock != 0 ? clock : USUAL_CLOCK;
    const uint32_t divisor = (clock + (2 * speed) - 1) / (2 * speed);

    (void)timer_wait(STATUS, COMMAND_BUSY | DATA_BUSY, false, WAIT);
    write_slowly(CONTROL_1, pi_read(CONTROL_1) & ~(uint32_t)CLOCK_ON);
    write_slowly(CONTROL_1, (pi_read(CONTROL_1) & ~0xFFC0u) | (divisor & 0xFF) << 8 |
                                (divisor >> 8 & 3) << 6 | LONGEST_TIME | CLOCK_ALLOWED);
    const bool is_steady = timer_wait(CONTROL_1, CLOCK_STEADY, true, WAIT);
    write_slowly(CONTROL_1, pi_read(CONTROL_1) | CLOCK_ON);
    timer_delay(1000);
    return is_steady;
}

/* The pins inside the Pi that go to the card can be connected to either of two controllers. On a
   Pi 3 the one used here may be connected to the wireless chip instead. */
static bool reset(void)
{
    pins_set(34, 39, PIN_IN);
    pins_set(48, 53, PIN_3);
    write_slowly(CONTROL_0, 0);
    write_slowly(CONTROL_1, RESET_ALL);
    if (!timer_wait(CONTROL_1, RESET_ALL, false, WAIT) || !set_clock(SLOW)) {
        return false;
    }
    write_slowly(HAPPENED_MASK, UINT32_MAX);
    return true;
}

/* Waits until the card has started, and finds out how it counts. */
static bool wait_for_card(void)
{
    enum {
        CHECK = 0x1AA, /* 3.3 volts, and something to send back */
        VOLTAGE = 0x00FF8000,
        CAN_BE_LARGE = 1 << 30,
        TRIES = 100,
    };

    const bool is_new = command(CHECK_VOLTAGE, CHECK) && (pi_read(ANSWER) & 0xFFF) == CHECK;

    if (!is_new) {
        recover(); /* an old card doesn't answer that */
    }
    for (uint32_t i = 0; i < TRIES; i++) {
        if (!command_of_cards(START, VOLTAGE | (is_new ? CAN_BE_LARGE : 0), 0)) {
            return false;
        }
        const uint32_t answer = pi_read(ANSWER);
        if (answer >> 31 != 0) {
            is_large = (answer & CAN_BE_LARGE) != 0;
            return true;
        }
        timer_delay(10000);
    }
    return false;
}

/* Some bits of the 128 that describe the card. The controller leaves out the last 8. */
static uint32_t bits_of(const uint32_t *description, uint32_t first, uint32_t count)
{
    uint32_t bits = 0;

    for (uint32_t i = 0; i < count; i++) {
        const uint32_t place = first + i - 8;

        bits |= (description[place / 32] >> (place % 32) & 1) << i;
    }
    return bits;
}

static uint32_t block_count(void)
{
    uint32_t description[4];

    for (uint32_t i = 0; i < 4; i++) {
        description[i] = pi_read(ANSWER + (4 * i));
    }
    if (bits_of(description, 126, 2) != 0) {
        return (bits_of(description, 48, 22) + 1) * 1024;
    }
    const uint32_t shift = bits_of(description, 47, 3) + 2 + bits_of(description, 80, 4);
    return (bits_of(description, 62, 12) + 1) << shift >> 9;
}

static uint32_t card_start(void)
{
    if (!reset() || !command(GO_IDLE, 0) || !wait_for_card() || !command(ALL_SEND_IDENTITY, 0) ||
        !command(SEND_ADDRESS, 0)) {
        return 0;
    }
    const uint32_t card = pi_read(ANSWER) & 0xFFFF0000;
    if (!command(SEND_SIZE, card)) {
        return 0;
    }
    const uint32_t count = block_count();
    if (!command(SELECT, card) || !command_of_cards(SET_WIRES, 2, card)) {
        return 0;
    }
    write_slowly(CONTROL_0, FOUR_WIRES);
    return set_clock(FAST) && command(SET_BLOCK, BLOCK) ? count : 0;
}

/* The card is the only disc. system/discs.c finds more in it. */
struct block_device *hardware_find_disc(uint32_t number)
{
    static struct blocks card = {.read = card_read, .write = card_write};

    if (number != 0) {
        return 0;
    }
    const uint32_t count = card_start();
    if (count == 0) {
        return 0;
    }
    blocks_start(&card, count);
    return &card.device;
}
