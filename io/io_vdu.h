/* The VDU codes. */
#ifndef IO_VDU_H
#define IO_VDU_H

enum {
    VDU_PRINT_ONLY = 1, /* sends the next byte to the printer and not to the screen */
    VDU_PRINTER_ON = 2,
    VDU_PRINTER_OFF = 3,
    VDU_TEXT_CURSOR = 4,
    VDU_GRAPHICS_CURSOR = 5, /* text goes there */
    VDU_ENABLE = 6,
    VDU_BELL = 7,
    VDU_BACK = 8,
    VDU_FORWARD = 9,
    VDU_DOWN = 10,
    VDU_UP = 11,
    VDU_CLEAR = 12,
    VDU_RETURN = 13,
    VDU_CLEAR_GRAPHICS = 16,
    VDU_COLOUR = 17,
    VDU_GRAPHICS_COLOUR = 18,
    VDU_PALETTE = 19,
    VDU_DEFAULT_COLOURS = 20,
    VDU_DISABLE = 21,
    VDU_MODE = 22,
    VDU_DEFINE = 23,
    VDU_GRAPHICS_WINDOW = 24,
    VDU_PLOT = 25,
    VDU_DEFAULT_WINDOWS = 26,
    VDU_TEXT_WINDOW = 28,
    VDU_ORIGIN = 29,
    VDU_HOME = 30,
    VDU_TAB = 31,
    VDU_DELETE = 127,
};

#endif
