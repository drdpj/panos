/* The BBC Micro's VDU drivers: what each byte that is written to the screen does. */
#include "io_vdu.h"
#include "io_graphics.h"
#include "io_ports.h"
#include "io_screen.h"
#include "io_sound.h"

/* How many bytes follow each VDU code. */
enum {
    LONGEST_PARAMETERS = 9,
};

static const uint8_t parameter_count[32] = {
    [1] = 1,  [17] = 1, [18] = 2, [19] = 5, [22] = 1, [23] = 9,
    [24] = 8, [25] = 5, [28] = 4, [29] = 4, [31] = 2,
};

static bool enabled = true; /* between VDU 21 and VDU 6, nothing is shown */

/* A VDU code whose parameters are still arriving. */
static uint8_t pending_code;
static uint8_t parameters[LONGEST_PARAMETERS];
static unsigned parameters_received;
static unsigned parameters_wanted; /* 0 when no code is pending */

/* The mode at the start, and bits of a byte that says what the drivers are doing. */
enum {
    MODE_AT_START = 3, /* 25 rows of 80 columns */
    MODE_COUNT = 8,
    STATUS_PRINTER = 0x01,
    STATUS_NO_SCROLL = 0x02,
    STATUS_GRAPHICS_CURSOR = 0x20,
    STATUS_DISABLED = 0x80,
};

static uint8_t mode = MODE_AT_START;
static bool text_at_graphics; /* after VDU 5 */
static bool printer_is_on;    /* after VDU 2 */

uint8_t io_vdu_mode(void)
{
    return mode;
}

uint8_t io_vdu_status(void)
{
    return (
        uint8_t)((printer_is_on ? STATUS_PRINTER : 0) | (screen_scrolls() ? 0 : STATUS_NO_SCROLL) |
                 (text_at_graphics ? STATUS_GRAPHICS_CURSOR : 0) | (enabled ? 0 : STATUS_DISABLED));
}

/* A program can write to the byte. Only one bit of it does anything here. */
void io_vdu_set_status(uint8_t value)
{
    screen_set_scrolling((value & STATUS_NO_SCROLL) == 0);
}

uint8_t io_vdu_variable(uint32_t number)
{
    enum {
        CURRENT_MODE = 0x55,
    };

    return number == CURRENT_MODE ? mode
                                  : (uint8_t)(screen_variable(number) | graphics_variable(number));
}

uint8_t io_vdu_queue(void)
{
    return (uint8_t)(parameters_received - parameters_wanted);
}

static void set_mode(uint8_t number)
{
    mode = number % MODE_COUNT;
    text_at_graphics = false;
    picture_set_mode(mode);
    screen_reset();
    graphics_reset();
}

/* VDU 23: gives a character a shape. The numbers below those of characters are for other things,
   and only those for the cursor and the start of the screen are here. */
static void define(const uint8_t *given)
{
    enum {
        VIDEO_REGISTER = 0, /* changes a register of the video chip */
        CURSOR = 1,
        CURSOR_START = 10, /* a register, and so are the next two */
        SCREEN_START_HIGH = 12,
        SCREEN_START_LOW = 13,
        CURSOR_KIND = 0x60,
        CURSOR_OFF = 0x20,
    };

    if (given[0] >= ' ') {
        shape_define(given[0], given + 1);
    } else if (given[0] == CURSOR && !text_at_graphics) {
        show_cursor(given[1] != 0);
    } else if (given[0] == VIDEO_REGISTER && given[1] == CURSOR_START) {
        show_cursor((given[2] & CURSOR_KIND) != CURSOR_OFF);
    } else if (given[0] == VIDEO_REGISTER &&
               (given[1] == SCREEN_START_HIGH || given[1] == SCREEN_START_LOW)) {
        show_set_start(given[1] == SCREEN_START_LOW, given[2]);
    }
}

/* VDU 4 and 5. In a mode with no graphics, they do nothing. */
static void set_text_at_graphics(bool on)
{
    if (picture_mode->has_graphics) {
        text_at_graphics = on;
        show_cursor(!on);
    }
}

/* If the cursor is then outside, it goes to the top left corner. After VDU 5 the graphics cursor
   does that and not the text cursor, which stays outside. */
static void set_text_window(const uint8_t *given)
{
    if (!screen_set_window(given[0], given[1], given[2], given[3]) || !screen_cursor_is_outside()) {
        return;
    }
    if (text_at_graphics) {
        (void)graphics_move(VDU_HOME);
    } else {
        screen_home();
    }
}

/* Obeys a code that is about graphics or colours. Returns false for any other. */
static bool obey_graphics(uint8_t code)
{
    switch (code) {
    case VDU_CLEAR_GRAPHICS:
        graphics_clear();
        break;
    case VDU_GRAPHICS_COLOUR:
        graphics_set_colour(parameters[0], parameters[1]);
        break;
    case VDU_PALETTE:
        palette_set(parameters[0], parameters[1]);
        break;
    case VDU_DEFAULT_COLOURS:
        screen_default_colours();
        graphics_default_colours();
        palette_reset();
        break;
    case VDU_GRAPHICS_WINDOW:
        graphics_set_window(parameters);
        break;
    case VDU_PLOT:
        if (picture_mode->has_graphics) {
            graphics_plot(parameters);
        }
        break;
    case VDU_DEFAULT_WINDOWS:
        screen_default_window();
        screen_home();
        graphics_default_windows();
        break;
    case VDU_ORIGIN:
        graphics_set_origin(parameters);
        break;
    default:
        return false;
    }
    return true;
}

/* Obeys a VDU code. Its parameters have arrived. */
/* NOLINTNEXTLINE(readability-function-size): it is a table */
static void obey(uint8_t code)
{
    if (obey_graphics(code) || (text_at_graphics && graphics_move(code))) {
        return;
    }
    switch (code) {
    case VDU_PRINT_ONLY:
        if (printer_is_on) {
            io_print_always(parameters[0]);
        }
        break;
    case VDU_PRINTER_ON:
    case VDU_PRINTER_OFF:
        printer_is_on = code == VDU_PRINTER_ON;
        break;
    case VDU_TEXT_CURSOR:
    case VDU_GRAPHICS_CURSOR:
        set_text_at_graphics(code == VDU_GRAPHICS_CURSOR);
        break;
    case VDU_BELL:
        io_sound_bell();
        break;
    case VDU_BACK:
        screen_back();
        break;
    case VDU_FORWARD:
        screen_forward();
        break;
    case VDU_DOWN:
        screen_down();
        break;
    case VDU_UP:
        screen_up();
        break;
    case VDU_CLEAR:
        screen_clear();
        break;
    case VDU_RETURN:
        screen_return();
        break;
    case VDU_COLOUR:
        screen_set_colour(parameters[0]);
        break;
    case VDU_DISABLE:
        enabled = false;
        break;
    case VDU_MODE:
        set_mode(parameters[0]);
        break;
    case VDU_DEFINE:
        define(parameters);
        break;
    case VDU_TEXT_WINDOW:
        set_text_window(parameters);
        break;
    case VDU_HOME:
        screen_home();
        break;
    case VDU_TAB:
        screen_move_to(parameters[0], parameters[1]);
        break;
    case VDU_DELETE:
        screen_delete();
        break;
    default:
        break;
    }
}

/* Takes a parameter, and obeys the code if it was the last one. While the screen is disabled,
   parameters are still counted. */
static void receive_parameter(uint8_t value)
{
    parameters[parameters_received] = value;
    parameters_received++;
    if (parameters_received == parameters_wanted) {
        parameters_wanted = 0;
        parameters_received = 0;
        if (enabled) {
            obey(pending_code);
        }
    }
}

static bool is_code(uint8_t c)
{
    return c < 32 || c == VDU_DELETE;
}

/* Besides characters, only the codes that move the cursor are printed. */
static bool is_printed(uint8_t c)
{
    return printer_is_on && (c >= ' ' || (c >= VDU_BACK && c <= VDU_RETURN));
}

/* Writes a character on the screen, or obeys a VDU code. */
bool io_vdu_write(uint8_t c)
{
    if (parameters_wanted != 0) {
        receive_parameter(c);
        screen_show_cursor();
        return false;
    }
    if (c < ' ' && parameter_count[c] != 0) {
        pending_code = c;
        parameters_received = 0;
        parameters_wanted = parameter_count[c];
        return false;
    }
    if (c == VDU_ENABLE) {
        enabled = true;
    } else if (enabled && is_code(c)) {
        obey(c);
    } else if (enabled && text_at_graphics) {
        graphics_put(c);
    } else if (enabled) {
        screen_put(c);
    }
    screen_show_cursor();
    return is_printed(c);
}

/* For the start. */
void io_vdu_start(void)
{
    set_mode(MODE_AT_START);
    screen_show_cursor();
}
