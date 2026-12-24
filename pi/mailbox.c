/* Asks the Pi's graphics chip for things. It started the Pi, and looks after the screen, the clocks
   and the power. A message goes to it through a register, and it puts the answer in the message. */
#include "pi.h"

enum {
    MAILBOX_READ = MAILBOX + 0x00,
    MAILBOX_READ_STATUS = MAILBOX + 0x18,
    MAILBOX_WRITE = MAILBOX + 0x20,
    MAILBOX_WRITE_STATUS = MAILBOX + 0x38,
    IS_FULL = 1u << 31,
    IS_EMPTY = 1u << 30,
    QUESTIONS = 8, /* which of its mailboxes this is */
};

/* A message has these words, then what is asked for, and then a 0. */
enum {
    MESSAGE_SIZE = 0,
    MESSAGE_RESULT = 1,
    MESSAGE_WHAT = 2,
    MESSAGE_ROOM = 3, /* in bytes, for the question and for the answer */
    MESSAGE_DONE = 4,
    MESSAGE_WORDS = 5,
    MOST_WORDS = 320,
    LONGEST_WAIT = 1000000, /* microseconds */
};

static const uint32_t ANSWERED = 0x80000000u;

/* What can be asked. */
enum {
    GET_OPTIONS = 0x50001,
    SET_POWER = 0x28001,
    GET_CLOCK = 0x30002,
};

/* Sends a message, which is in memory that isn't cached, and waits for its answer. */
static bool send(const volatile uint32_t *message)
{
    const uint32_t letter = ((uint32_t)(uintptr_t)message | BUS_MEMORY) | QUESTIONS;

    if (!timer_wait(MAILBOX_WRITE_STATUS, IS_FULL, false, LONGEST_WAIT)) {
        return false;
    }
    pi_write(MAILBOX_WRITE, letter);
    do {
        if (!timer_wait(MAILBOX_READ_STATUS, IS_EMPTY, false, LONGEST_WAIT)) {
            return false;
        }
    } while (pi_read(MAILBOX_READ) != letter);
    pi_barrier();
    return message[MESSAGE_RESULT] == ANSWERED;
}

static volatile bool is_busy;

bool mailbox_is_busy(void)
{
    return is_busy;
}

/* Puts a question in the message, and gets the answer from it. */
static bool ask(uint32_t what, uint32_t *words, uint32_t count)
{
    volatile uint32_t *const message = (volatile uint32_t *)(uintptr_t)SHARED_MAILBOX;

    if (count > MOST_WORDS) {
        return false;
    }
    message[MESSAGE_SIZE] = (MESSAGE_WORDS + count + 1) * (uint32_t)sizeof *message;
    message[MESSAGE_RESULT] = 0;
    message[MESSAGE_WHAT] = what;
    message[MESSAGE_ROOM] = count * (uint32_t)sizeof *message;
    message[MESSAGE_DONE] = 0;
    for (uint32_t i = 0; i < count; i++) {
        message[MESSAGE_WORDS + i] = words[i];
    }
    message[MESSAGE_WORDS + count] = 0;
    if (!send(message)) {
        return false;
    }
    for (uint32_t i = 0; i < count; i++) {
        words[i] = message[MESSAGE_WORDS + i];
    }
    return true;
}

/* An interrupt can call this if mailbox_is_busy returns false. */
bool mailbox_ask(uint32_t what, uint32_t *words, uint32_t count)
{
    is_busy = true;
    const bool is_answered = ask(what, words, count);
    is_busy = false;
    return is_answered;
}

/* The text in the file cmdline.txt, or what QEMU's -append has. Some of it is the Pi's own. */
void mailbox_get_options(char *to, uint32_t size)
{
    static uint32_t words[MOST_WORDS];

    to[0] = 0;
    if (!mailbox_ask(GET_OPTIONS, words, MOST_WORDS)) {
        return;
    }
    const char *const from = (const char *)words;
    uint32_t length = 0;
    while (length < size - 1 && length < MOST_WORDS * 4 && from[length]) {
        to[length] = from[length];
        length++;
    }
    to[length] = 0;
}

/* Turns a part of the chip on, and waits until it is. */
void mailbox_power(uint32_t device)
{
    enum {
        ON_AND_WAIT = 3,
    };

    uint32_t words[] = {device, ON_AND_WAIT};

    (void)mailbox_ask(SET_POWER, words, 2);
}

uint32_t mailbox_clock(uint32_t clock)
{
    uint32_t words[] = {clock, 0};

    return mailbox_ask(GET_CLOCK, words, 2) ? words[1] : 0;
}
