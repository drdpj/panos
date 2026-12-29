/* Finds what is plugged into USB, going through hubs. */
#include "usb.h"

enum {
    MOST_DEVICES = 16,
    MOST_PORTS = 8,
    LONGEST_DESCRIPTION = 255,
};

/* Kinds of description, and where things are in them. */
enum {
    DESCRIBE_DEVICE = 1,
    DESCRIBE_CONFIGURATION = 2,
    DESCRIBE_INTERFACE = 4,
    DESCRIBE_ENDPOINT = 5,
    DESCRIBE_LAYOUT = 0x21, /* only for CLASS_HID */
    DESCRIBE_HUB = 0x29,
    DEVICE_PACKET_SIZE = 7,
    CONFIGURATION_LENGTH = 2,
    CONFIGURATION_NUMBER = 5,
    INTERFACE_NUMBER = 2,
    INTERFACE_CLASS = 5,
    INTERFACE_SUBCLASS = 6,
    INTERFACE_PROTOCOL = 7,
    LAYOUT_SIZE = 7, /* in DESCRIBE_LAYOUT */
    ENDPOINT_NUMBER = 2,
    ENDPOINT_KIND = 3,
    ENDPOINT_PACKET_SIZE = 4,
    HUB_PORTS = 2,
    HUB_DELAY = 5, /* in units of 2 milliseconds */
    CLASS_HID = 3, /* keyboards and mice */
    CLASS_HUB = 9,
};

enum {
    SUBCLASS_BOOT = 1, /* it can send the simple reports that a PC's BIOS uses */
    IS_IN = 0x80,      /* in an endpoint's number */
    KIND_MASK = 3,
    KIND_INTERRUPT = 3,
};

/* A hub's port. */
enum {
    PORT_RESET = 4,
    PORT_POWER = 8,
    PORT_WAS_CONNECTED = 16,
    PORT_WAS_RESET = 20,
    STATUS_CONNECTED = 1 << 0,
    STATUS_LOW_SPEED = 1 << 9,
    STATUS_HIGH_SPEED = 1 << 10,
    STATUS_WAS_RESET = 1 << 20,
};

static struct usb_device devices[MOST_DEVICES];
static uint32_t device_count;

static bool ask(const struct usb_device *device, uint32_t type, uint32_t request, uint32_t value,
                uint32_t index)
{
    const struct usb_request whole = {
        .type = (uint8_t)type,
        .request = (uint8_t)request,
        .value = (uint16_t)value,
        .index = (uint16_t)index,
    };

    return usb_control(device, &whole, 0);
}

static bool get_description(const struct usb_device *device, uint32_t type, uint32_t kind,
                            uint8_t *to, uint32_t length)
{
    const struct usb_request request = {
        .type = (uint8_t)(USB_TO_US | type),
        .request = USB_GET_DESCRIPTOR,
        .value = (uint16_t)(kind << 8),
        .length = (uint16_t)length,
    };

    return usb_control(device, &request, to);
}

/* Gives a device that has just been reset an address of its own. There can only be one at a time
   that has none. Returns false if there isn't room, or it doesn't answer. */
static bool add_device(struct usb_device device)
{
    uint8_t start[8] = {0};

    if (device_count == MOST_DEVICES) {
        return false;
    }
    device.address = 0;
    device.packet_size = 8; /* every kind has at least this */
    if (!get_description(&device, 0, DESCRIBE_DEVICE, start, sizeof start) ||
        !ask(&device, 0, USB_SET_ADDRESS, device_count + 1, 0)) {
        return false;
    }
    timer_delay(10000);
    device.address = device_count + 1;
    device.packet_size = start[DEVICE_PACKET_SIZE];
    devices[device_count] = device;
    device_count++;
    return true;
}

/* ---- Hubs ---- */

static bool ask_port(const struct usb_device *hub, uint32_t request, uint32_t feature,
                     uint32_t port)
{
    return ask(hub, USB_OF_CLASS | USB_ABOUT_PORT, request, feature, port);
}

static uint32_t port_status(const struct usb_device *hub, uint32_t port)
{
    const struct usb_request request = {
        .type = USB_TO_US | USB_OF_CLASS | USB_ABOUT_PORT,
        .request = USB_GET_STATUS,
        .index = (uint16_t)port,
        .length = 4,
    };
    uint8_t status[4] = {0};

    return usb_control(hub, &request, status) ? bytes_get(status, 4) : 0;
}

/* Resets a port, and adds what is plugged into it. */
static void look_at_port(const struct usb_device *hub, uint32_t port)
{
    struct usb_device device = {.speed = USB_FULL};
    uint32_t status = port_status(hub, port);

    if ((status & STATUS_CONNECTED) == 0) {
        return;
    }
    (void)ask_port(hub, USB_CLEAR_FEATURE, PORT_WAS_CONNECTED, port);
    (void)ask_port(hub, USB_SET_FEATURE, PORT_RESET, port);
    for (uint32_t i = 0; i < 20 && (status & STATUS_WAS_RESET) == 0; i++) {
        timer_delay(10000);
        status = port_status(hub, port);
    }
    (void)ask_port(hub, USB_CLEAR_FEATURE, PORT_WAS_RESET, port);
    timer_delay(20000);

    if ((status & STATUS_HIGH_SPEED) != 0) {
        device.speed = USB_HIGH;
    } else if ((status & STATUS_LOW_SPEED) != 0) {
        device.speed = USB_LOW;
    }
    if (hub->speed == USB_HIGH && device.speed != USB_HIGH) {
        device.is_passed_on = true;
        device.hub = hub->address;
        device.hub_port = port;
    } else {
        device.is_passed_on = hub->is_passed_on; /* by a hub before this one */
        device.hub = hub->hub;
        device.hub_port = hub->hub_port;
    }
    (void)add_device(device);
}

static void look_through_hub(const struct usb_device *hub)
{
    uint8_t description[8] = {0};

    if (!get_description(hub, USB_OF_CLASS, DESCRIBE_HUB, description, sizeof description)) {
        return;
    }
    uint32_t ports = description[HUB_PORTS];
    ports = ports < MOST_PORTS ? ports : MOST_PORTS;
    for (uint32_t port = 1; port <= ports; port++) {
        (void)ask_port(hub, USB_SET_FEATURE, PORT_POWER, port);
    }
    timer_delay((description[HUB_DELAY] * 2000u) + 150000);
    for (uint32_t port = 1; port <= ports; port++) {
        look_at_port(hub, port);
    }
}

/* ---- What a device is ---- */

/* The inputs that have been found. */
struct list {
    struct usb_input *inputs;
    uint32_t count;
    uint32_t most;
};

/* Adds to the list what one piece of a device's description says. "open" is the input that the
   piece is about, or null. Returns the input that the next is about. */
static struct usb_input *add_piece(struct list *list, const struct usb_device *device,
                                   const uint8_t *piece, struct usb_input *open)
{
    if (piece[1] == DESCRIBE_INTERFACE) {
        if (piece[INTERFACE_CLASS] != CLASS_HID || list->count == list->most) {
            return 0;
        }
        const bool is_simple = piece[INTERFACE_SUBCLASS] == SUBCLASS_BOOT;
        const struct usb_input new = {
            .device = device,
            .interface = piece[INTERFACE_NUMBER],
            .protocol = is_simple ? piece[INTERFACE_PROTOCOL] : (uint32_t)USB_OTHER,
        };

        open = &list->inputs[list->count];
        *open = new;
        list->count++;
    } else if (open && piece[1] == DESCRIBE_LAYOUT) {
        open->description_size = bytes_get(piece + LAYOUT_SIZE, 2);
    } else if (open && piece[1] == DESCRIBE_ENDPOINT && (piece[ENDPOINT_NUMBER] & IS_IN) != 0 &&
               (piece[ENDPOINT_KIND] & KIND_MASK) == KIND_INTERRUPT) {
        const uint32_t size = bytes_get(piece + ENDPOINT_PACKET_SIZE, 2);

        open->endpoint = piece[ENDPOINT_NUMBER] & ~(uint32_t)IS_IN;
        open->packet_size = size < USB_LONGEST_REPORT ? size : (uint32_t)USB_LONGEST_REPORT;
    }
    return open;
}

/* Reads a whole description. Returns whether the device is a hub. */
static bool add_inputs(struct list *list, const struct usb_device *device,
                       const uint8_t *description, uint32_t length)
{
    struct usb_input *open = 0;
    bool is_hub = false;
    uint32_t place = 0;

    /* A piece begins with its length. The array has zeros after the last. */
    while (place + 1 < length && description[place] != 0) {
        const uint8_t *const piece = description + place;

        is_hub |= piece[1] == DESCRIBE_INTERFACE && piece[INTERFACE_CLASS] == CLASS_HUB;
        open = add_piece(list, device, piece, open);
        place += piece[0];
    }
    return is_hub;
}

/* Turns a device on if it is of any use here. Looks through a hub. */
static void look_at_device(const struct usb_device *device, struct list *list)
{
    enum {
        LONGEST_PIECE = 16, /* as far as this looks */
    };

    static uint8_t description[LONGEST_DESCRIPTION + LONGEST_PIECE];
    const uint32_t count = list->count;

    bytes_clear(description, sizeof description);
    if (!get_description(device, 0, DESCRIBE_CONFIGURATION, description, LONGEST_DESCRIPTION)) {
        return;
    }
    const uint32_t length = bytes_get(description + CONFIGURATION_LENGTH, 2);
    const uint32_t room = length < LONGEST_DESCRIPTION ? length : (uint32_t)LONGEST_DESCRIPTION;
    const bool is_hub = add_inputs(list, device, description, room);

    if (!is_hub && list->count == count) {
        return;
    }
    if (!ask(device, 0, USB_SET_CONFIGURATION, description[CONFIGURATION_NUMBER], 0)) {
        list->count = count;
    } else if (is_hub) {
        look_through_hub(device);
    }
}

uint32_t usb_find_inputs(struct usb_input *inputs, uint32_t most)
{
    struct list list = {.inputs = inputs, .most = most};
    struct usb_device first = {0};

    if (!usb_start(&first.speed) || !add_device(first)) {
        return 0;
    }
    /* A hub adds more devices to the end. */
    for (uint32_t i = 0; i < device_count; i++) {
        look_at_device(&devices[i], &list);
    }
    return list.count;
}
