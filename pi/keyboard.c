/* A USB keyboard with the UK layout. It gives the characters that a BBC Micro's would, as
   x86/keyboard.c does:
     - the pound sign is 96, so the ` key gives a pound sign too
     - Backspace and Delete give 127
     - F1 to F9 are the BBC Micro's f1 to f9, and F10 is f0. End is Copy

   It must be plugged in when the Pi starts. The keyboard is asked for the keys that are down, 100
   times in a second. The lights aren't here. */
#include "../io/io_keyboard.h"
#include "usb.h"

/* What the keyboard sends: which of 8 keys such as Shift are down, a byte that isn't used, and the
   numbers of up to 6 others. */
enum {
    REPORT_SIZE = 8,
    FIRST_KEY = 2,
    CONTROL_KEYS = 0x11,
    SHIFT_KEYS = 0x22,
};

/* The keys' numbers. Those from KEY_A to KEY_SLASH have characters, in the texts below. */
enum {
    KEY_A = 0x04,
    KEY_ENTER = 0x28,
    KEY_ESCAPE = 0x29,
    KEY_CAPS_LOCK = 0x39,
    KEY_F1 = 0x3A,
    KEY_F10 = 0x43,
    KEY_DELETE = 0x4C,
    KEY_END = 0x4D,
    KEY_RIGHT = 0x4F, /* then left, down and up */
    KEY_UP = 0x52,
    KEY_PAD = 0x54, /* the keys on the right, to KEY_PAD_END */
    KEY_PAD_END = 0x63,
    KEY_BESIDE_LEFT_SHIFT = 0x64,
};

enum {
    DELETE = 127,
    REPEAT_AFTER = 32, /* ticks */
    REPEAT_EVERY = 8,
};

static const char plain[] = "abcdefghijklmnopqrstuvwxyz1234567890"
                            "\r\033\177\t -=[]##;'`,./";
static const char shifted[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ!\"`$%^&*()"
                              "\r\033\177\t _+{}~~:@\0<>?";
static const char pad[] = "/*-+\r1234567890.";

static const struct usb_input *keyboard; /* or null */
static bool capitals;

/* ---- Keys ---- */

/* The character for a key, with Shift, Caps Lock and Ctrl, or 0 if it has none. */
static char character_for(uint8_t key, bool shift, bool control)
{
    char c = 0;

    if (key == KEY_BESIDE_LEFT_SHIFT) {
        c = shift ? '|' : '\\';
    } else if (key == KEY_DELETE) {
        c = DELETE;
    } else if (key >= KEY_PAD && key <= KEY_PAD_END) {
        c = pad[key - KEY_PAD];
    } else if (key >= KEY_A && key < KEY_A + sizeof plain - 1) {
        c = shift ? shifted[key - KEY_A] : plain[key - KEY_A];
    }
    if (capitals && ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'))) {
        c ^= 'a' - 'A';
    }
    if (control && c >= '@' && c < DELETE) {
        c &= 31;
    }
    return c;
}

static void press(uint8_t key, bool shift, bool control)
{
    static const uint8_t cursor_keys[] = {IO_KEY_RIGHT, IO_KEY_LEFT, IO_KEY_DOWN, IO_KEY_UP};
    const char c = character_for(key, shift, control);

    if (key == KEY_CAPS_LOCK) {
        capitals = !capitals;
    } else if (key == KEY_ESCAPE) {
        io_type_escape();
    } else if (key >= KEY_F1 && key <= KEY_F10) {
        io_type_function((uint8_t)(IO_KEY_FUNCTION + ((key - KEY_F1 + 1) % 10)));
    } else if (key == KEY_END) {
        io_type_function(IO_KEY_COPY);
    } else if (key >= KEY_RIGHT && key <= KEY_UP) {
        io_type_function(cursor_keys[key - KEY_RIGHT]);
    } else if (c != 0) {
        io_type((uint8_t)c, key == KEY_ENTER || c == DELETE);
    }
}

/* ---- Reports ---- */

static bool has_key(const uint8_t *report, uint8_t key)
{
    for (uint32_t i = FIRST_KEY; i < REPORT_SIZE; i++) {
        if (report[i] == key) {
            return true;
        }
    }
    return false;
}

static bool get_report(uint8_t *report)
{
    const struct usb_request request = {
        .type = USB_TO_US | USB_OF_CLASS | USB_ABOUT_INTERFACE,
        .request = 1,
        .value = 0x100,
        .index = (uint16_t)keyboard->interface,
        .length = REPORT_SIZE,
    };

    return usb_control(keyboard->device, &request, report);
}

/* Presses the keys that are down now but weren't before. The last of them repeats while it is
   down. */
void keyboard_tick(void)
{
    static uint8_t old[REPORT_SIZE];
    static uint8_t repeating; /* 0 if none is */
    static uint32_t repeat_in;
    uint8_t report[REPORT_SIZE] = {0};

    if (!keyboard || !get_report(report)) {
        return;
    }
    const bool shift = (report[0] & SHIFT_KEYS) != 0;
    const bool control = (report[0] & CONTROL_KEYS) != 0;

    io_hold(shift, control, capitals);
    for (uint32_t i = FIRST_KEY; i < REPORT_SIZE; i++) {
        /* Numbers below KEY_A mean no key, or too many at once. */
        if (report[i] >= KEY_A && !has_key(old, report[i])) {
            press(report[i], shift, control);
            repeating = report[i] == KEY_CAPS_LOCK ? 0 : report[i];
            repeat_in = REPEAT_AFTER;
        }
    }
    if (repeating != 0 && !has_key(report, repeating)) {
        repeating = 0;
    }
    if (repeating != 0) {
        repeat_in--;
        if (repeat_in == 0) {
            press(repeating, shift, control);
            repeat_in = REPEAT_EVERY;
        }
    }
    bytes_copy(old, report, sizeof old);
    io_hold(shift, control, capitals);
}

/* Finds the keyboard, and asks it for simple reports. */
void keyboard_start(void)
{
    enum {
        SET_IDLE = 0x0A,
        SET_PROTOCOL = 0x0B,
        MOST_INPUTS = 8,
    };

    static struct usb_input inputs[MOST_INPUTS];
    struct usb_request request = {
        .type = USB_OF_CLASS | USB_ABOUT_INTERFACE,
        .request = SET_PROTOCOL,
    };

    const uint32_t count = usb_find_inputs(inputs, MOST_INPUTS);
    for (uint32_t i = 0; i < count && !keyboard; i++) {
        keyboard = inputs[i].protocol == USB_KEYBOARD ? &inputs[i] : 0;
    }
    if (keyboard) {
        request.index = (uint16_t)keyboard->interface;
        (void)usb_control(keyboard->device, &request, 0);
        request.request = SET_IDLE;
        (void)usb_control(keyboard->device, &request, 0);
    }
}
