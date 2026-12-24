/* Console: the screen and keyboard. From Panos 1.40, module 47 (147EC to 14FA3).

   There are two ways to use them. The usual one ("tt:", "kb:" and "vdu:") reads whole lines, which
   the user can edit, and shows control characters on the screen in a form that can be read. The
   raw one ("rawkb:" and "rawvdu:") passes each character on as it is.

   console_device.c opens the devices, and console_stream.c has the streams that use them.

   DIFFERENT: the original writes to the Tube's register itself, which on a BBC Micro does the same
   as OS_WRCH. Here Machine_WriteChar does it. */
#include "device.h"

/* Characters with a meaning when a line is read. */
enum {
    END_OF_FILE = 4,  /* Ctrl-D */
    DELETE_LINE = 21, /* Ctrl-U */
    ESCAPE = 27,
    DELETE = 127,
};

/* The BBC Micro's OS_BYTE calls that are used here. */
enum {
    OSBYTE_SET_OUTPUT = 3,
    OSBYTE_ACKNOWLEDGE_ESCAPE = 126,
    OSBYTE_READ_KEY = 129,
};

enum {
    LONGEST_LINE = 255,
    /* A value for OSBYTE_SET_OUTPUT: the screen only, and not the printer. */
    NO_PRINTER = 4,
    /* What OSBYTE_READ_KEY returns in y, with the carry set, if no key was pressed in time. */
    TIMED_OUT = 255,
};

/* The line that is being read, or handed out. There is room for the character that ends it. */
static uint8_t line[LONGEST_LINE + 1];
static uint32_t line_length;
static uint32_t line_position; /* the next character to hand out */

/* Where the cursor is, to find the next tab stop. Raw output does not change it. */
static uint32_t column;

/* A key that GetRaw has returned but not taken, or a negative number if there is none. */
static int32_t waiting_key = -1;

/* Loses the rest of the line that was read. Acorn: 14C55 */
void Console_DiscardLine(void)
{
    line_length = 0;
    line_position = 0;
}

/* How many characters of the line are left to hand out. */
uint32_t Console_LineLeft(void)
{
    return line_length - line_position;
}

/* Loses the key that GetRaw is keeping. Acorn: 14A7A */
void Console_ForgetKey(void)
{
    waiting_key = -1;
}

/* Acorn: 14F8A */
void Console_Initialise(void)
{
    Console_ForgetKey();
    column = 0;
    Console_DiscardLine();
}

/* ---- The keyboard ---- */

/* Waits for a key, and returns its character. Returns the error IO_ESCAPE for Escape.
   It asks for a key for three hundredths of a second at a time. If an event is waiting between, it
   returns the error for that. Acorn: 14AA7 */
static result_t read_key(void)
{
    for (;;) {
        uint32_t x = 3;
        uint32_t y = 0;
        uint32_t carry;
        result_t result = Machine_OSByte(OSBYTE_READ_KEY, &x, &y, &carry);

        if (result < 0) {
            return result;
        }
        if (handler_event_waiting != 0) {
            return handler_event_error;
        }
        if (!carry) {
            return (result_t)x;
        }
        if (y != TIMED_OUT) {
            Machine_OSByte(OSBYTE_ACKNOWLEDGE_ESCAPE, &x, &y, &carry);
            return PANOS_ERROR(FACILITY_IO, IO_ESCAPE);
        }
    }
}

/* Returns the next key. If "take" is false, the next call returns it again. Escape is only a
   character here. Acorn: 14D5E */
result_t Console_GetRaw(bool take)
{
    int32_t key = waiting_key;

    Console_DiscardLine();
    if (key < 0) {
        key = read_key();
        if (key == PANOS_ERROR(FACILITY_IO, IO_ESCAPE)) {
            key = ESCAPE;
        }
        waiting_key = key;
        if (key < 0) {
            return key;
        }
    }
    if (take) {
        waiting_key = -1;
    }
    return key;
}

/* ---- The screen ---- */

/* Acorn: 14D93 */
result_t Console_PutRaw(uint8_t c)
{
    Machine_WriteChar(c);
    return 0;
}

/* Acorn: 14CA0 */
static void start_new_line(void)
{
    Machine_WriteChar('\r');
    Machine_WriteChar('\n');
    column = 0;
}

/* Writes a character that takes up one column. */
static void write_visible(uint8_t c)
{
    Machine_WriteChar(c);
    column++;
}

/* Writes spaces as far as the next tab stop. */
static void write_tab(void)
{
    do {
        write_visible(' ');
    } while (!Device_IsTab(column));
}

/* Writes a control character in a form that can be read, such as [07]. */
static void write_control(uint8_t c)
{
    static const char digits[] = "0123456789ABCDEF";

    if (c == '\f') {
        start_new_line();
    }
    write_visible('[');
    write_visible((uint8_t)digits[c / 16]);
    write_visible((uint8_t)digits[c % 16]);
    write_visible(']');
}

/* Acorn: 14CB6 */
result_t Console_Put(uint8_t c)
{
    switch (c) {
    case '\n':
        start_new_line();
        break;
    case '\r':
        Machine_WriteChar(c);
        column = 0;
        break;
    case '\t':
        write_tab();
        break;
    default:
        if (c < ' ' || c == DELETE) {
            write_control(c);
        } else {
            write_visible(c);
        }
        break;
    }
    return 0;
}

/* ---- Reading a line ---- */

/* Takes the last character off the line, and off the screen. A tab may have been several spaces,
   so this works out where the rest of the line ends. "start" is the column that the line began at.
   Acorn: 14B28 */
static void rub_out(uint32_t start)
{
    uint32_t end = start;

    line_length--;
    for (uint32_t i = 0; i < line_length; i++) {
        do {
            end++;
        } while (line[i] == '\t' && !Device_IsTab(end));
    }
    do {
        Machine_WriteChar(DELETE);
        column--;
    } while (column != end);
}

static bool ends_line(uint8_t c)
{
    return c == '\n' || c == END_OF_FILE;
}

/* Adds a character to the line, and shows it. If the line is full, rings the bell instead. */
static void add_to_line(uint8_t c)
{
    if (line_length >= LONGEST_LINE && !ends_line(c)) {
        Machine_WriteChar('\a');
        return;
    }
    line[line_length] = c;
    line_length++;
    if (c != END_OF_FILE) {
        Console_Put(c);
    }
}

/* Does what a key asks for. Control characters without a meaning are ignored. */
static void edit_line(uint8_t c, uint32_t start)
{
    if (c == DELETE) {
        if (line_length != 0) {
            rub_out(start);
        }
    } else if (c == DELETE_LINE) {
        while (line_length != 0) {
            rub_out(start);
        }
    } else if (c >= ' ' || c == '\t' || ends_line(c)) {
        add_to_line(c);
    }
}

/* Reads a line from the keyboard. Escape gives an error, and the line is lost.
   FAULT: after Escape, output to the printer should be turned back on, but it isn't.
   Acorn: 14B6F */
static result_t read_line(void)
{
    uint32_t output = NO_PRINTER;
    uint32_t start = column;
    uint32_t y = 0;
    uint32_t carry;
    uint8_t c;

    Machine_OSByte(OSBYTE_SET_OUTPUT, &output, &y, &carry); /* "output" is now the old value */
    Console_DiscardLine();
    do {
        result_t key = read_key();

        if (key < 0) {
            Console_DiscardLine();
            return key;
        }
        c = key == '\r' ? '\n' : (uint8_t)key;
        edit_line(c, start);
    } while (!ends_line(c));
    if (output != NO_PRINTER) {
        Machine_OSByte(OSBYTE_SET_OUTPUT, &output, &y, &carry);
    }
    return 0;
}

/* Returns the next character of the line, after reading a new line if there is none. If "take" is
   false, the next call returns it again. Acorn: 14C62 */
result_t Console_Get(bool take)
{
    if (line_position >= line_length) {
        result_t result = read_line();

        if (result < 0) {
            return result;
        }
    }

    uint8_t c = line[line_position];
    if (c == END_OF_FILE) {
        Console_DiscardLine();
        return PANOS_ERROR(FACILITY_IO, IO_END_OF_FILE);
    }
    if (take) {
        line_position++;
    }
    return c;
}
