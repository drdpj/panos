/* Starts the Pi's USB controller, and the port that it has. On most Pis a hub inside is plugged
   into that. The controller is a DesignWare one, as in many other machines. */
#include "usb.h"

enum {
    MEMORY_USE = USB + 0x008, /* how it reaches memory */
    USB_USE = USB + 0x00C,
    RESET = USB + 0x010,
    QUEUE_IN = USB + 0x024, /* where its three queues are, and their sizes */
    QUEUE_OUT = USB + 0x028,
    QUEUE_TIMED = USB + 0x100,
    HOST_USE = USB + 0x400,
    FRAME_SIZE = USB + 0x404,
    PORT = USB + 0x440,
    POWER = USB + 0xE00,
};

/* Bits of those. */
enum {
    BY_ITSELF = 1 << 5, /* it reads and writes memory without the processor */
    WAIT_FOR_WRITES = 1 << 4,
    WIDE_CHIP = 1 << 3, /* these two choose another kind of chip for the socket */
    OTHER_CHIP = 1 << 4,
    BE_HOST = 1 << 29,
    RESET_NOW = 1 << 0,
    EMPTY_IN = 1 << 4,
    EMPTY_OUT = 1 << 5,
    EVERY_QUEUE = 16 << 6,
    PORT_CONNECTED = 1 << 0,
    PORT_CHANGES = 0x2E, /* writing a 1 to any of these clears it. One turns the port off */
    PORT_RESET = 1 << 8,
    PORT_POWER = 1 << 12,
    PORT_SPEED_SHIFT = 17,
};

static const uint32_t IS_IDLE = 1u << 31;

enum {
    USB_POWER = 3, /* what the graphics chip calls it */
    WORDS_IN_QUEUE = 1024,
    FRAME = 60000, /* a millisecond, in cycles. For high speed there are 8 frames in that */
    WAIT = 100000,
};

static bool reset_controller(void)
{
    if (!timer_wait(RESET, IS_IDLE, true, WAIT)) {
        return false;
    }
    pi_write(RESET, RESET_NOW);
    if (!timer_wait(RESET, RESET_NOW, false, WAIT)) {
        return false;
    }
    timer_delay(100000);
    return true;
}

static void set_queues(void)
{
    pi_write(QUEUE_IN, WORDS_IN_QUEUE);
    pi_write(QUEUE_OUT, WORDS_IN_QUEUE << 16 | WORDS_IN_QUEUE);
    pi_write(QUEUE_TIMED, WORDS_IN_QUEUE << 16 | (2 * WORDS_IN_QUEUE));
    pi_write(RESET, EMPTY_OUT | EVERY_QUEUE);
    (void)timer_wait(RESET, EMPTY_OUT, false, WAIT);
    pi_write(RESET, EMPTY_IN);
    (void)timer_wait(RESET, EMPTY_IN, false, WAIT);
}

static void set_port(uint32_t bits, uint32_t value)
{
    const uint32_t old = pi_read(PORT) & ~(uint32_t)PORT_CHANGES;

    pi_write(PORT, (old & ~bits) | value);
}

bool usb_start(enum usb_speed *speed)
{
    mailbox_power(USB_POWER);
    pi_write(POWER, 0);
    if (!reset_controller()) {
        return false;
    }
    pi_write(USB_USE, (pi_read(USB_USE) & ~(uint32_t)(WIDE_CHIP | OTHER_CHIP)) | BE_HOST);
    if (!reset_controller()) {
        return false;
    }
    pi_write(MEMORY_USE, BY_ITSELF | WAIT_FOR_WRITES);
    pi_write(HOST_USE, 0);
    set_queues();
    set_port(PORT_POWER, PORT_POWER);
    if (!timer_wait(PORT, PORT_CONNECTED, true, 5 * WAIT)) {
        return false;
    }
    timer_delay(100000); /* the plug may still be moving */
    set_port(PORT_RESET, PORT_RESET);
    timer_delay(60000);
    set_port(PORT_RESET, 0);
    timer_delay(20000);
    *speed = (enum usb_speed)(pi_read(PORT) >> PORT_SPEED_SHIFT & 3);
    pi_write(FRAME_SIZE, *speed == USB_HIGH ? FRAME / 8 : FRAME);
    return (pi_read(PORT) & PORT_CONNECTED) != 0;
}
