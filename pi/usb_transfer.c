/* Moves data over USB, a packet at a time. This waits for each, so it needs no interrupts. */
#include "usb.h"

/* The first of the controller's channels. No other is used. */
enum {
    CHANNEL = USB + 0x500,
    CHANNEL_USE = CHANNEL + 0x00,
    CHANNEL_HUB = CHANNEL + 0x04,
    CHANNEL_HAPPENED = CHANNEL + 0x08,
    CHANNEL_SIZE = CHANNEL + 0x10,
    CHANNEL_MEMORY = CHANNEL + 0x14,
};

enum {
    FRAME_NUMBER = USB + 0x408, /* for high speed there are 8 in a millisecond */
};

/* Bits of those. */
enum {
    ENDPOINT_SHIFT = 11,
    IS_IN = 1 << 15,
    IS_LOW_SPEED = 1 << 17,
    IS_TIMED = 3 << 18, /* an interrupt transfer, as USB calls it */
    ONE_AT_A_TIME = 1 << 20,
    ADDRESS_SHIFT = 22,
    IN_ODD_FRAME = 1 << 29,
    STOP = 1 << 30,
    HUB_SHIFT = 7,
    WHOLE_PACKET = 3 << 14, /* a hub can also be given a part of one */
    IS_ANSWER = 1 << 16,
    IS_DONE = 1 << 0, /* these are in CHANNEL_HAPPENED */
    HAS_STOPPED = 1 << 1,
    ACCEPTED = 1 << 5,
    HUB_NOT_YET = 1 << 6, /* the hub has no answer from the device */
    REFUSED = 0x70C,      /* the device won't, or something else is wrong */
    EVERYTHING = 0x7FF,
    ONE_PACKET = 1 << 19,
    SIZE_MASK = 0x7FFFF,
    KIND_SHIFT = 29,
};

static const uint32_t START = 1u << 31;
static const uint32_t THROUGH_HUB = 1u << 31;

/* Which packet this is. The two kinds of data take turns, so that a lost one is noticed. */
enum packet {
    PACKET_EVEN = 0,
    PACKET_ODD = 2,
    PACKET_REQUEST = 3,
};

enum {
    LONGEST_PACKET = 64,
    TRIES = 200,
    STEP_WAIT = 10000, /* microseconds */
};

/* A direction, a kind and a length: all about one packet but its data and its device. */
struct step {
    uint32_t endpoint; /* 0 for control. Any other is an interrupt transfer */
    bool is_in;
    enum packet packet;
    uint32_t length;
};

/* Memory that the controller can see. */
static volatile uint8_t *buffer(void)
{
    return (volatile uint8_t *)(pi_shared + SHARED_USB);
}

/* What an interrupt transfer has beside the usual. It says whether the next frame is odd. */
static uint32_t timed_use(uint32_t endpoint)
{
    if (endpoint == 0) {
        return 0;
    }
    return endpoint << ENDPOINT_SHIFT | IS_TIMED |
           ((pi_read(FRAME_NUMBER) & 1) == 0 ? IN_ODD_FRAME : 0);
}

/* Has the channel do one thing, and says what happened. */
static uint32_t run_channel(const struct usb_device *device, const struct step *step,
                            uint32_t through_hub)
{
    const uint32_t use = device->packet_size | (step->is_in ? IS_IN : 0) |
                         (device->speed == USB_LOW ? IS_LOW_SPEED : 0) | ONE_AT_A_TIME |
                         device->address << ADDRESS_SHIFT | timed_use(step->endpoint);
    const uint32_t size = step->is_in ? device->packet_size : step->length;

    pi_write(CHANNEL_HAPPENED, EVERYTHING);
    pi_write(CHANNEL_HUB, through_hub);
    pi_write(CHANNEL_SIZE, size | ONE_PACKET | (uint32_t)step->packet << KIND_SHIFT);
    pi_write(CHANNEL_MEMORY, pi_bus(pi_shared + SHARED_USB));
    pi_write(CHANNEL_USE, use | START);
    if (!timer_wait(CHANNEL_HAPPENED, HAS_STOPPED, true, STEP_WAIT)) {
        pi_write(CHANNEL_USE, use | START | STOP);
        (void)timer_wait(CHANNEL_HAPPENED, HAS_STOPPED, true, STEP_WAIT);
        return 0;
    }
    return pi_read(CHANNEL_HAPPENED);
}

/* A hub that passes a packet on takes it first, and is then asked how it went. */
static uint32_t run_through_hub(const struct usb_device *device, const struct step *step)
{
    const uint32_t hub = THROUGH_HUB | WHOLE_PACKET | device->hub << HUB_SHIFT | device->hub_port;
    uint32_t happened = run_channel(device, step, hub);

    if ((happened & ACCEPTED) == 0) {
        return happened;
    }
    for (uint32_t i = 0; i < TRIES; i++) {
        timer_delay(125); /* the time between the frames of high speed */
        happened = run_channel(device, step, hub | IS_ANSWER);
        if ((happened & HUB_NOT_YET) == 0) {
            break;
        }
    }
    return happened;
}

/* Sends or gets a packet, trying again if need be. Returns how many bytes there were, or -1. */
static int32_t move_packet(const struct usb_device *device, const struct step *step)
{
    for (uint32_t i = 0; i < TRIES; i++) {
        const uint32_t happened =
            device->is_passed_on ? run_through_hub(device, step) : run_channel(device, step, 0);

        if ((happened & REFUSED) != 0) {
            return -1;
        }
        if ((happened & IS_DONE) != 0) {
            const uint32_t left = pi_read(CHANNEL_SIZE) & SIZE_MASK;

            return step->is_in ? (int32_t)(device->packet_size - left) : (int32_t)step->length;
        }
        timer_delay(50);
    }
    return -1;
}

/* Moves the data of a request. */
static bool move_data(const struct usb_device *device, bool is_in, uint8_t *data, uint32_t length)
{
    struct step step = {.is_in = is_in, .packet = PACKET_ODD};
    uint32_t done = 0;

    while (done < length) {
        const uint32_t left = length - done;

        step.length = left < device->packet_size ? left : device->packet_size;
        for (uint32_t i = 0; !is_in && i < step.length; i++) {
            buffer()[i] = data[done + i];
        }
        const int32_t moved = move_packet(device, &step);
        if (moved < 0) {
            return false;
        }
        for (uint32_t i = 0; is_in && i < (uint32_t)moved && i < left; i++) {
            data[done + i] = buffer()[i];
        }
        done += (uint32_t)moved;
        if ((uint32_t)moved < device->packet_size) {
            break; /* a short packet is the last */
        }
        step.packet = step.packet == PACKET_ODD ? PACKET_EVEN : PACKET_ODD;
    }
    return true;
}

bool usb_control(const struct usb_device *device, const struct usb_request *request, void *data)
{
    const bool is_in = (request->type & USB_TO_US) != 0;
    const struct step first = {.packet = PACKET_REQUEST, .length = sizeof *request};
    /* The last packet is empty, and goes the other way. */
    const struct step last = {.is_in = !is_in || request->length == 0, .packet = PACKET_ODD};

    for (uint32_t i = 0; i < sizeof *request; i++) {
        buffer()[i] = ((const uint8_t *)request)[i];
    }
    return move_packet(device, &first) >= 0 && move_data(device, is_in, data, request->length) &&
           move_packet(device, &last) >= 0;
}

/* ---- Reports ---- */

/* A hub asks a slow device in the next millisecond, and must be told early in this one. It has the
   answer for only a short time after that. None of this has been tried on a real Pi. */
static uint32_t poll_through_hub(const struct usb_device *device, const struct step *step)
{
    enum {
        FRAMES = 8,
        LAST_TO_START = 3,
        FRAME = 125, /* microseconds */
        ANSWERS = 4,
    };

    const uint32_t hub = THROUGH_HUB | WHOLE_PACKET | device->hub << HUB_SHIFT | device->hub_port;

    for (uint32_t i = 0; i < FRAMES && pi_read(FRAME_NUMBER) % FRAMES > LAST_TO_START; i++) {
        timer_delay(FRAME);
    }
    uint32_t happened = run_channel(device, step, hub);
    if ((happened & ACCEPTED) == 0) {
        return happened;
    }
    timer_delay(FRAME);
    for (uint32_t i = 0; i < ANSWERS; i++) {
        timer_delay(FRAME);
        happened = run_channel(device, step, hub | IS_ANSWER);
        if ((happened & HUB_NOT_YET) == 0) {
            break;
        }
    }
    return happened;
}

uint32_t usb_poll(struct usb_input *input, uint8_t *to)
{
    struct usb_device device = *input->device;
    const struct step step = {
        .endpoint = input->endpoint,
        .is_in = true,
        .packet = input->is_odd ? PACKET_ODD : PACKET_EVEN,
    };

    if (input->endpoint == 0) {
        return 0;
    }
    device.packet_size = input->packet_size;
    const uint32_t happened =
        device.is_passed_on ? poll_through_hub(&device, &step) : run_channel(&device, &step, 0);
    if ((happened & IS_DONE) == 0 || (happened & REFUSED) != 0) {
        return 0;
    }
    const uint32_t left = pi_read(CHANNEL_SIZE) & SIZE_MASK;
    const uint32_t length = left < device.packet_size ? device.packet_size - left : 0;
    for (uint32_t i = 0; i < length; i++) {
        to[i] = buffer()[i];
    }
    input->is_odd = !input->is_odd;
    return length;
}
