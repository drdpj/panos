/* Device: what the device drivers share. From Panos 1.40, module 23 (06E88 to 075AF).
   device_name.c has the part that takes names apart.

   Not here: buffers for drivers (073AF, 073E6). */
#include "port_devices.h"

enum {
    COLUMNS = 256,
    BITS_IN_WORD = 32,
    TAB_WIDTH = 8, /* after Device_ResetConsole */
};

enum {
    OSBYTE_SET_INPUT = 2,
    OSBYTE_SET_OUTPUT = 3,
    INPUT_FROM_KEYBOARD = 0,
    OUTPUT_WITHOUT_PRINTER = 4,
};

/* One bit for each column that has a tab stop. There are none at first, as in the original. */
static uint32_t tab_stops[COLUMNS / BITS_IN_WORD];

/* The devices that every program has. */
static const struct {
    const char *name;
    driver_t driver;
} built_in_devices[] = {
    {"null", Null_Driver},   {"rawvdu", Console_Driver}, {"rawkb", Console_Driver},
    {"kb", Console_Driver},  {"bbc", Console_Driver},    {"tt", Console_Driver},
    {"vdu", Console_Driver},
};

/* ---- Errors ---- */

/* Acorn: 06EC1 */
result_t Device_Error(uint32_t code)
{
    return Error_WithText(FACILITY_IO, code, "", 1);
}

/* Acorn: 06EAD */
result_t Device_ErrorWithText(uint32_t code, const char *text, uint32_t count)
{
    return Error_WithText(FACILITY_IO, code, text, count);
}

/* ---- Tab stops ---- */

/* Is there a tab stop at a column? Every column past the last is one, so that a tab always ends.
   Acorn: 06EEE */
bool Device_IsTab(uint32_t column)
{
    if (column >= COLUMNS) {
        return true;
    }
    return (tab_stops[column / BITS_IN_WORD] >> (column % BITS_IN_WORD) & 1u) != 0;
}

static void clear_tabs(void)
{
    for (uint32_t i = 0; i < COLUMNS / BITS_IN_WORD; i++) {
        tab_stops[i] = 0;
    }
}

static void set_tab(uint32_t column)
{
    tab_stops[column / BITS_IN_WORD] |= 1u << (column % BITS_IN_WORD);
}

/* Puts a tab stop at each '*' in a string, and takes away the old ones. Acorn: 06F14 */
result_t Device_SetTabs(const char *stops, uint32_t count)
{
    uint32_t length = String_LengthC(stops, count);

    if (length > COLUMNS) {
        return Device_Error(IO_LINE_TOO_LONG);
    }
    clear_tabs();
    for (uint32_t column = 0; column < length; column++) {
        if (stops[column] == '*') {
            set_tab(column);
        }
    }
    return 0;
}

/* Fills an array with a '*' for each tab stop, and spaces between. Acorn: 06F6A */
void Device_GetTabs(char *stops, uint32_t count)
{
    uint32_t columns = count < COLUMNS ? count : COLUMNS;

    for (uint32_t column = 0; column < columns; column++) {
        stops[column] = Device_IsTab(column) ? '*' : ' ';
    }
    if (columns < count) {
        stops[columns] = 0;
    }
}

/* Makes the console usual again: the keyboard, the screen without the printer, and a tab stop at
   every eighth column. The name is ours. Acorn: 0756C */
void Device_ResetConsole(void)
{
    uint32_t x = OUTPUT_WITHOUT_PRINTER;
    uint32_t y = 0;
    uint32_t carry;

    Machine_OSByte(OSBYTE_SET_OUTPUT, &x, &y, &carry);
    x = INPUT_FROM_KEYBOARD;
    y = 0;
    Machine_OSByte(OSBYTE_SET_INPUT, &x, &y, &carry);
    clear_tabs();
    for (uint32_t column = 0; column < COLUMNS; column += TAB_WIDTH) {
        set_tab(column);
    }
}

/* ---- Starting, and programs ---- */

/* Starts the drivers. Acorn: 06E88 */
void Device_Initialise(void)
{
    Device_SetDefault(NIL);
    Console_Initialise();
}

/* Adds the devices that every program has. If one can't be added, it is left out.
   The original also adds those for files here, and makes the filing system that the BBC Micro is
   using the default device. Here disc/filing_device.c does that, serial_device.c adds the printer
   and the serial port, and store_device.c adds the store. Acorn: 07414, 073FF */
void Device_AddAll(void)
{
    for (unsigned i = 0; i < sizeof built_in_devices / sizeof *built_in_devices; i++) {
        const char *name = built_in_devices[i].name;

        (void)IO_AddDevice(name, String_LengthS(name), built_in_devices[i].driver);
    }
}

/* A program is about to run. What was typed for the last one is lost. Acorn: 06E97, 14A95 */
void Device_PushEnvironment(void)
{
    Console_DiscardLine();
    Printer_ChangeEnvironment();
}

/* A program has ended. Acorn: 06EA2, 14A9E */
void Device_PopEnvironment(void)
{
    Console_DiscardLine();
    Printer_ChangeEnvironment();
}
