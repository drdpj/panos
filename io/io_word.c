/* OS_WORD, for programs that call the BBC Micro. Few of its calls mean anything here. The rest
   do nothing, as on a BBC Micro without what they are for. */
#include "../panos/machine.h"
#include "io_calls.h"
#include "io_graphics.h"
#include "io_processor.h"
#include "io_screen.h"
#include "io_sound.h"

enum {
    OSWORD_READ_CLOCK = 1,
    OSWORD_SET_CLOCK = 2,
    OSWORD_READ_TIMER = 3, /* this counts up, and an event happens when it gets to 0 */
    OSWORD_SET_TIMER = 4,
    OSWORD_READ_MEMORY = 5, /* a byte in the I/O processor */
    OSWORD_WRITE_MEMORY = 6,
    OSWORD_SOUND = 7,
    OSWORD_READ_DOT = 9,
    OSWORD_READ_SHAPE = 10,
    OSWORD_READ_PALETTE = 11,
    OSWORD_SET_PALETTE = 12,
    OSWORD_READ_GRAPHICS_CURSORS = 13,
    OSWORD_FOR_USERS = 224, /* from here up. Without a program in the BBC Micro to answer them,
                               they were a bad command */
    OSWORD_EDIT = 240,
    BAD_COMMAND = 254,
    CLOCK_SIZE = 5,
};

static const uint32_t vdu_status_address = 0xFFFF00D0;

static struct time_stamp timer_start; /* what the clock said when the timer was 0 */

static void put_stamp(uint8_t *block, const struct time_stamp *stamp)
{
    for (uint32_t i = 0; i < CLOCK_SIZE; i++) {
        block[i] = (uint8_t)(i < 4 ? stamp->low >> (8 * i) : stamp->high);
    }
}

static struct time_stamp get_stamp(const uint8_t *block)
{
    const struct time_stamp stamp = {
        .low = (uint32_t)block[0] | (uint32_t)block[1] << 8 | (uint32_t)block[2] << 16 |
               (uint32_t)block[3] << 24,
        .high = block[4],
    };

    return stamp;
}

static struct time_stamp difference(const struct time_stamp *a, const struct time_stamp *b)
{
    const struct time_stamp result = {
        .low = a->low - b->low,
        .high = a->high - b->high - (a->low < b->low ? 1 : 0),
    };

    return result;
}

/* The first four bytes of a block. */
static uint32_t block_address(const uint8_t *block)
{
    return get_stamp(block).low;
}

/* One byte of the memory shows what the VDU drivers are doing, and Edit changes it. */
static uint8_t read_memory(uint32_t address)
{
    return address == vdu_status_address ? io_vdu_status() : io_read(address);
}

static void write_memory(uint32_t address, uint8_t value)
{
    if (address == vdu_status_address) {
        io_vdu_set_status(value);
    } else {
        io_write(address, value);
    }
}

/* The calls about the picture. Returns false for any other. */
static bool picture_call(uint32_t a, uint8_t *block)
{
    switch (a) {
    case OSWORD_READ_DOT:
        block[4] = graphics_read(block);
        return true;
    case OSWORD_READ_SHAPE:
        for (uint32_t i = 0; i < CHARACTER_SIZE; i++) {
            block[1 + i] = shape_of(block[0])[i];
        }
        return true;
    case OSWORD_READ_PALETTE:
        block[1] = palette_get(block[0]);
        block[2] = 0;
        block[3] = 0;
        block[4] = 0;
        return true;
    case OSWORD_SET_PALETTE:
        palette_set(block[0], block[1]);
        return true;
    case OSWORD_READ_GRAPHICS_CURSORS:
        place_write_cursors(block);
        return true;
    default:
        return false;
    }
}

result_t io_word(uint32_t a, uint8_t *block)
{
    struct time_stamp now;
    struct time_stamp stamp;

    Machine_ReadClock(&now);
    switch (a) {
    case OSWORD_READ_CLOCK:
        put_stamp(block, &now);
        break;
    case OSWORD_SET_CLOCK:
        stamp = get_stamp(block);
        Machine_SetClock(&stamp);
        break;
    case OSWORD_READ_TIMER:
        stamp = difference(&now, &timer_start);
        put_stamp(block, &stamp);
        break;
    case OSWORD_SET_TIMER:
        stamp = get_stamp(block);
        timer_start = difference(&now, &stamp);
        break;
    case OSWORD_READ_MEMORY:
        block[4] = read_memory(block_address(block));
        break;
    case OSWORD_WRITE_MEMORY:
        write_memory(block_address(block), block[4]);
        break;
    case OSWORD_SOUND:
        io_sound(block);
        break;
    default:
        if (picture_call(a, block)) {
            break;
        }
        if (a == OSWORD_EDIT && io_edit_is_running()) {
            io_edit_word(block);
        } else if (a >= OSWORD_FOR_USERS) {
            return PANOS_ERROR(FACILITY_BBC, BAD_COMMAND);
        }
    }
    return 0;
}
