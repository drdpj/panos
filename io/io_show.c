/* What the machine shows: the BBC Micro's picture, the cursor on it, and what flashes. */
#include "io_picture.h"
#include "io_screen.h"

enum {
    LINES_FOR_DOT = 2, /* on the machine's picture */
};

/* Where the machine wants its picture, or null if it has none. */
static uint8_t *output;

volatile bool show_is_held;
static volatile bool is_changed[PICTURE_HEIGHT]; /* these lines aren't shown yet */

/* The compiler must not put this before the change that it is about. */
void show_changed(uint32_t y)
{
    __atomic_signal_fence(__ATOMIC_SEQ_CST);
    is_changed[y] = true;
}

/* ---- Where the picture starts ---- */

/* The video chip shows the screen's memory from any place, in steps of 8 bytes, which are called
   cells here. After the last cell it goes on from the first. When all of the screen scrolls, MOS
   moves that place by a row. A program can move it too, with VDU 23, for a smooth scroll.

   Here "dots" always begins with MOS's place, so only a program's move from there matters. */
static uint32_t mos_start; /* MOS's place, in cells from the start of the screen's memory */
static uint32_t moved;     /* how many cells a program's is after that */
static uint8_t start_registers[2];

enum {
    LARGE_WIDTH =
        640, /* the modes with 20 KB have 80 cells in a row, and those with 10 KB have 40 */
    MEMORY_END = 0x8000,
    CELL_SIZE = 8,
};

static bool is_large(void)
{
    return picture_mode->width * picture_mode->colours > LARGE_WIDTH;
}

static uint32_t cells_in_row(void)
{
    return is_large() ? 80 : 40;
}

static uint32_t cell_count(void)
{
    return cells_in_row() * picture_mode->rows;
}

static void show_all(void)
{
    for (uint32_t y = 0; y < PICTURE_HEIGHT; y++) {
        show_changed(y);
    }
}

static void set_registers(void)
{
    const uint32_t first = (MEMORY_END / CELL_SIZE) - cell_count() + mos_start;

    start_registers[0] = (uint8_t)(first >> 8);
    start_registers[1] = (uint8_t)first;
    if (moved != 0) {
        moved = 0;
        show_all();
    }
}

void show_from_start(void)
{
    mos_start = 0;
    set_registers();
}

void show_scrolled(bool up)
{
    const uint32_t step = up ? cells_in_row() : cell_count() - cells_in_row();

    mos_start = (mos_start + step) % cell_count();
    set_registers();
}

/* DIFFERENT: the modes without graphics have a part of memory that isn't shown, and MODE 7 has
   another kind of address. A program can't move those here. */
void show_set_start(bool low_register, uint8_t value)
{
    const uint32_t count = cell_count();
    const uint32_t first_of_memory = (MEMORY_END / CELL_SIZE) - count;

    if (!picture_mode->has_graphics) {
        return;
    }
    start_registers[low_register ? 1 : 0] = value;
    const uint32_t first = (uint32_t)start_registers[0] << 8 | start_registers[1];
    if (first >= first_of_memory) {
        moved = (first - first_of_memory + count - mos_start) % count;
        show_all();
    }
}

/* Which dot is shown at a place, if a program has moved the start. */
static uint8_t moved_dot(uint32_t x, uint32_t y)
{
    const uint32_t cells = cells_in_row();
    const uint32_t wide = picture_mode->width / cells;
    const uint32_t cell = (((y / CHARACTER_SIZE) * cells) + (x / wide) + moved) % cell_count();

    return picture_dot(((cell % cells) * wide) + (x % wide),
                       ((cell / cells) * CHARACTER_SIZE) + (y % CHARACTER_SIZE));
}

/* ---- Lines ---- */

/* In the modes with gaps between the rows, some lines are always black. */
static bool is_in_gap(uint32_t y)
{
    return y >= picture_mode->rows * picture_mode->row_height ||
           y % picture_mode->row_height >= CHARACTER_SIZE;
}

/* Shows a line of dots twice, one line below the other. */
static void show_line(uint32_t y)
{
    const uint32_t wide = HARDWARE_PICTURE_WIDTH / picture_mode->width;
    uint8_t *first = output + (y * LINES_FOR_DOT * HARDWARE_PICTURE_WIDTH);
    uint8_t *second = first + HARDWARE_PICTURE_WIDTH;
    uint32_t to = 0;

    for (uint32_t x = 0; x < picture_mode->width; x++) {
        const uint8_t colour = moved == 0 ? picture_dot(x, y) : moved_dot(x, y);

        for (uint32_t i = 0; i < wide; i++) {
            first[to] = colour;
            second[to] = colour;
            to++;
        }
    }
}

static void show_lines(void)
{
    if (moved != 0) {
        show_all(); /* a change can be seen on another line */
    }
    for (uint32_t y = 0; y < PICTURE_HEIGHT; y++) {
        if (is_changed[y]) {
            is_changed[y] = false;
            if (!is_in_gap(y)) {
                show_line(y);
            }
        }
    }
}

/* ---- The cursor ---- */

struct place {
    uint32_t column;
    uint32_t row;
};

static struct place cursor;          /* where it should be */
static bool cursor_is_wanted = true; /* the program hasn't turned it off */
static struct place shown_cursor;    /* where it is in the machine's picture */
static bool cursor_is_shown;
static bool cursor_is_hidden; /* the machine doesn't want any */

/* Changes the lines of the machine's picture where the cursor is to their inverse, or back. */
static void draw_cursor(void)
{
    const uint32_t height = picture_mode->row_height * LINES_FOR_DOT;
    const uint32_t width = HARDWARE_PICTURE_WIDTH / picture_mode->columns;
    const uint32_t first = picture_mode->is_teletext ? 18 : 14;
    /* In teletext a colour's number has two colours of the 8, from its bit 2 up. */
    const uint8_t change = picture_mode->is_teletext ? 0xFC : COLOUR_INVERSE;

    for (uint32_t line = first; line < height; line++) {
        uint8_t *to = output + (((shown_cursor.row * height) + line) * HARDWARE_PICTURE_WIDTH) +
                      (shown_cursor.column * width);

        for (uint32_t x = 0; x < width; x++) {
            to[x] ^= change;
        }
    }
}

static void remove_cursor(void)
{
    if (cursor_is_shown) {
        draw_cursor();
        cursor_is_shown = false;
    }
}

static void add_cursor(void)
{
    shown_cursor = cursor;
    cursor_is_shown = true;
    draw_cursor();
}

void show_cursor_at(uint32_t column, uint32_t row)
{
    cursor.column = column;
    cursor.row = row;
    hardware_place_cursor(column, row);
}

void show_cursor(bool on)
{
    cursor_is_wanted = on;
    hardware_show_cursor(on);
}

void io_vdu_hide_cursor(bool is_hidden)
{
    cursor_is_hidden = is_hidden;
}

/* ---- Time ---- */

/* How long each thing takes, in ticks. The BBC Micro counts its pictures, of which there are 50 in
   a second: 16 for each half of the cursor's flash and 25 for each of two flashing colours.
   Flashing teletext is hidden for 16 of 64. */
enum {
    CURSOR_TICKS = 32,
    COLOUR_TICKS = 50,
    TELETEXT_TICKS = 128,
    TELETEXT_OFF_TICKS = 32,
};

/* The clock's interrupt calls this, and so does what stops the machine. */
void io_vdu_refresh(void)
{
    const uint32_t now = hardware_ticks();

    if (!output || show_is_held) {
        return;
    }
    remove_cursor();
    if (picture_mode->is_teletext) {
        teletext_draw(output, now % TELETEXT_TICKS < TELETEXT_OFF_TICKS);
    } else {
        palette_flash(now / COLOUR_TICKS % 2 != 0);
        show_lines();
    }
    if (cursor_is_wanted && !cursor_is_hidden && moved == 0 && now / CURSOR_TICKS % 2 == 0) {
        add_cursor();
    }
}

void io_vdu_wait(void)
{
    const uint32_t ticks_in_frame = HARDWARE_TICKS_IN_SECOND / 50;
    const uint32_t frame = hardware_ticks() / ticks_in_frame;

    while (output && hardware_ticks() / ticks_in_frame == frame) {
        hardware_wait();
    }
}

/* ---- Modes ---- */

/* Tells the machine that there is no text, not even on the right of a mode with fewer columns. */
static void clear_text(void)
{
    const struct cell empty = {.c = ' '};

    hardware_set_rows(picture_mode->rows);
    for (uint32_t y = 0; y < picture_mode->rows; y++) {
        for (uint32_t x = 0; x < HARDWARE_COLUMNS; x++) {
            hardware_set_cell(x, y, empty);
        }
    }
}

/* All of a picture is drawn after this. */
static void begin_picture(uint8_t *picture)
{
    for (uint32_t i = 0; picture && i < HARDWARE_PICTURE_WIDTH * HARDWARE_PICTURE_HEIGHT; i++) {
        picture[i] = picture_mode->is_teletext ? 0 : COLOUR_BLACK;
    }
    show_all();
}

void io_vdu_add_picture(void)
{
    uint8_t *const picture = hardware_picture();

    begin_picture(picture);
    output = picture;
}

void show_start(void)
{
    output = hardware_picture();
    cursor_is_shown = false;
    clear_text();
    show_cursor_at(0, 0);
    show_cursor(true);
    begin_picture(output);
    if (picture_mode->is_teletext) {
        teletext_start();
    }
    palette_reset();
    show_from_start();
}
