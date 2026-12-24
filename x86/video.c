/* Characters on the PC's screen, for a PC with no picture (picture.c). A copy of them is kept in
   any case, and tests/typist.py reads that.

   The video chip is a VGA. The BIOS has set it to 80 columns by 25 rows, with characters that
   are 16 lines high, on a picture of 400 lines. For 32 rows this makes a picture of 480 lines, with
   characters of 15 lines. The last line of each is then missing, and few characters use it. The
   characters are 8 dots wide, as on the BBC Micro, and not 9, so that they meet. */
#include "pc.h"

enum {
    MISCELLANEOUS_WRITE = 0x3C2,
    MISCELLANEOUS_READ = 0x3CC,
    CONTROLLER_INDEX = 0x3D4,
    CONTROLLER_DATA = 0x3D5,
    LOCK_REGISTER = 0x11, /* the highest bit of this stops the first eight from being changed */
    LOCK = 0x80,
    LINES_480 = 0xC0, /* in the miscellaneous register */
    CLOCK = 0x0C,     /* the same. 0 is the one for 640 dots across */
    SEQUENCER = 0x3C4,
    CLOCKING = 1, /* a register of that */
    EIGHT_DOTS = 0x01,
    RESET = 0, /* another. The clock must be stopped while it changes */
    RESET_ON = 1,
    RESET_OFF = 3,
    REGISTER_COUNT = 8,
    CURSOR_REGISTER = 0x0A,
    CURSOR_HIGH = 0x0E, /* its place */
    CURSOR_LOW = 0x0F,
    CURSOR_OFF = 0x20, /* in that */
};

/* ---- Cells ---- */

/* The pound sign's codes. */
enum {
    BBC_POUND = 96,
    PC_POUND = 156,
};

/* The screen's memory. Each cell has a character, and its colours in the high byte. */
static volatile uint16_t *const screen = (volatile uint16_t *)0xB8000;

/* The copy. Its address is one that nothing else uses, and typist.py knows it. */
struct text_copy {
    uint16_t cells[HARDWARE_MOST_ROWS * HARDWARE_COLUMNS];
    uint32_t cursor_x;
    uint32_t cursor_y;
};

static volatile struct text_copy *const copy = (volatile struct text_copy *)0x80000;

/* The PC's numbers for the BBC Micro's colours: black, red, green, yellow, blue, magenta, cyan and
   white. Each is its own opposite: 4 is blue there, and red here. */
static const uint8_t pc_colours[8] = {0, 4, 2, 6, 1, 5, 3, 7};

static uint8_t pc_character(uint8_t c)
{
    return c == BBC_POUND ? PC_POUND : c;
}

void hardware_set_cell(uint32_t x, uint32_t y, struct cell cell)
{
    const uint32_t colours =
        (uint32_t)pc_colours[cell.behind % 8] << 4 | pc_colours[cell.colour % 8];

    const uint32_t place = (y * HARDWARE_COLUMNS) + x;

    copy->cells[place] = (uint16_t)(colours << 8 | pc_character(cell.c));
    if (!hardware_picture()) {
        screen[place] = copy->cells[place];
    }
}

struct cell hardware_get_cell(uint32_t x, uint32_t y)
{
    const uint16_t bits = copy->cells[(y * HARDWARE_COLUMNS) + x];
    const uint8_t c = (uint8_t)bits;
    const struct cell cell = {
        .c = c == PC_POUND ? BBC_POUND : c,
        .colour = pc_colours[bits >> 8 & 7],
        .behind = pc_colours[bits >> 12 & 7],
    };

    return cell;
}

/* ---- Rows ---- */

/* The registers that say how many lines there are, and how high the characters. The
   one with the lock is last. */
static const uint8_t numbers[REGISTER_COUNT] = {0x06, 0x07, 0x09, 0x10, 0x12, 0x15, 0x16, 0x11};
static const uint8_t for_32_rows[REGISTER_COUNT] = {0x0B, 0x3E, 0x4E, 0xEA, 0xDF, 0xE7, 0x04, 0x0C};

static uint8_t from_bios[REGISTER_COUNT];
static uint8_t miscellaneous_from_bios;
static uint8_t clocking_from_bios;
static bool is_known;

static void write_sequencer(uint8_t number, uint8_t value)
{
    outb(SEQUENCER, number);
    outb(SEQUENCER + 1, value);
}

static uint8_t read_register(uint8_t number)
{
    outb(CONTROLLER_INDEX, number);
    return inb(CONTROLLER_DATA);
}

static void write_register(uint8_t number, uint8_t value)
{
    outb(CONTROLLER_INDEX, number);
    outb(CONTROLLER_DATA, value);
}

static void remember_bios(void)
{
    for (uint32_t i = 0; i < REGISTER_COUNT; i++) {
        from_bios[i] = read_register(numbers[i]);
    }
    miscellaneous_from_bios = inb(MISCELLANEOUS_READ);
    outb(SEQUENCER, CLOCKING);
    clocking_from_bios = inb(SEQUENCER + 1);
    is_known = true;
}

/* The rate of the dots, how many make a character, and how many lines the monitor will see. */
static void set_clock(uint8_t miscellaneous, uint8_t clocking)
{
    write_sequencer(RESET, RESET_ON);
    outb(MISCELLANEOUS_WRITE, miscellaneous);
    write_sequencer(CLOCKING, clocking);
    write_sequencer(RESET, RESET_OFF);
}

void hardware_set_rows(uint32_t rows)
{
    const bool usual = rows == HARDWARE_USUAL_ROWS;
    const uint8_t *values = usual ? from_bios : for_32_rows;

    if (hardware_picture()) {
        return;
    }
    if (!is_known) {
        remember_bios();
    }
    if (usual) {
        set_clock(miscellaneous_from_bios, clocking_from_bios);
    } else {
        set_clock((uint8_t)((miscellaneous_from_bios & ~(uint32_t)CLOCK) | LINES_480),
                  (uint8_t)(clocking_from_bios | EIGHT_DOTS));
    }
    write_register(LOCK_REGISTER, (uint8_t)(read_register(LOCK_REGISTER) & ~(uint32_t)LOCK));
    for (uint32_t i = 0; i < REGISTER_COUNT; i++) {
        write_register(numbers[i], values[i]);
    }
}

/* ---- The cursor ---- */

void hardware_place_cursor(uint32_t x, uint32_t y)
{
    const uint32_t position = (y * HARDWARE_COLUMNS) + x;

    copy->cursor_x = x;
    copy->cursor_y = y;
    write_register(CURSOR_HIGH, (uint8_t)(position >> 8));
    write_register(CURSOR_LOW, (uint8_t)position);
}

void hardware_show_cursor(bool on)
{
    const uint8_t old = read_register(CURSOR_REGISTER);

    write_register(CURSOR_REGISTER,
                   on ? (uint8_t)(old & ~(uint32_t)CURSOR_OFF) : (uint8_t)(old | CURSOR_OFF));
}

/* ---- The shapes of characters ---- */

/* The shapes are in a part of the chip's memory that the processor can't usually reach. These are
   the registers that decide what it reaches, and what they must be for that. */
struct setting {
    uint16_t port; /* the register's number goes here, and its value in the port after */
    uint8_t number;
    uint8_t value;
};

enum {
    GRAPHICS = 0x3CE,
    SETTING_COUNT = 4,
    ROOM_FOR_SHAPE = 32,
};

static const struct setting for_shapes[SETTING_COUNT] = {
    {SEQUENCER, 0x02, 0x04}, /* write to the third plane */
    {SEQUENCER, 0x04, 0x07}, /* one byte after another */
    {GRAPHICS, 0x05, 0x00},
    {GRAPHICS, 0x06, 0x04}, /* at A0000 */
};

static uint8_t change(const struct setting *setting, uint8_t value)
{
    const uint16_t data = (uint16_t)(setting->port + 1);

    outb(setting->port, setting->number);
    const uint8_t old = inb(data);
    outb(data, value);
    return old;
}

/* The BBC Micro's characters have half as many lines as the PC's, so each line is used twice. */
void hardware_define_character(uint8_t c, const uint8_t *shape)
{
    volatile uint8_t *const shapes = (volatile uint8_t *)0xA0000;
    uint8_t old[SETTING_COUNT];

    if (hardware_picture()) {
        return;
    }
    for (uint32_t i = 0; i < SETTING_COUNT; i++) {
        old[i] = change(&for_shapes[i], for_shapes[i].value);
    }
    for (uint32_t line = 0; line < 2 * HARDWARE_SHAPE_HEIGHT; line++) {
        shapes[(pc_character(c) * ROOM_FOR_SHAPE) + line] = shape[line / 2];
    }
    for (uint32_t i = 0; i < SETTING_COUNT; i++) {
        (void)change(&for_shapes[i], old[i]);
    }
}
