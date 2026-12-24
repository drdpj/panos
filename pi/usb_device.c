/* Finds what is plugged into USB, going through hubs, until there is a keyboard. */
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
    DESCRIBE_HUB = 0x29,
    DEVICE_PACKET_SIZE = 7,
    CONFIGURATION_LENGTH = 2,
    CONFIGURATION_NUMBER = 5,
    INTERFACE_NUMBER = 2,
    INTERFACE_CLASS = 5,
    HUB_PORTS = 2,
    HUB_DELAY = 5, /* in units of 2 milliseconds */
    CLASS_HID = 3, /* keyboards and mice */
    CLASS_HUB = 9,
};

/* A keyboard has this too, if it can send the simple reports that a PC's BIOS uses. */
enum {
    SUBCLASS_BOOT = 1,
    PROTOCOL_KEYBOARD = 1,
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

/* Finds a part of a device that is of some class. Returns null if there is none. */
static const uint8_t *find_interface(const uint8_t *description, uint32_t length, uint32_t class)
{
    uint32_t place = 0;

    while (place + INTERFACE_CLASS + 2 < length && description[place] != 0) {
        const uint8_t *const part = description + place;
        const bool is_keyboard = part[INTERFACE_CLASS + 1] == SUBCLASS_BOOT &&
                                 part[INTERFACE_CLASS + 2] == PROTOCOL_KEYBOARD;

        if (part[1] == DESCRIBE_INTERFACE && part[INTERFACE_CLASS] == class &&
            (class != CLASS_HID || is_keyboard)) {
            return part;
        }
        place += part[0];
    }
    return 0;
}

/* Turns a device on if it is a hub or a keyboard. Looks through a hub. Returns whether it is a
   keyboard. */
static bool look_at_device(const struct usb_device *device, uint32_t *interface)
{
    static uint8_t description[LONGEST_DESCRIPTION];

    bytes_clear(description, sizeof description);
    if (!get_description(device, 0, DESCRIBE_CONFIGURATION, description, sizeof description)) {
        return false;
    }
    const uint32_t length = bytes_get(description + CONFIGURATION_LENGTH, 2);
    const uint32_t room = length < sizeof description ? length : sizeof description;
    const uint8_t *const hub = find_interface(description, room, CLASS_HUB);
    const uint8_t *const keyboard = find_interface(description, room, CLASS_HID);

    if ((!hub && !keyboard) ||
        !ask(device, 0, USB_SET_CONFIGURATION, description[CONFIGURATION_NUMBER], 0)) {
        return false;
    }
    if (hub) {
        look_through_hub(device);
        return false;
    }
    *interface = keyboard[INTERFACE_NUMBER];
    return true;
}

const struct usb_device *usb_find_keyboard(uint32_t *interface)
{
    struct usb_device first = {0};

    if (!usb_start(&first.speed) || !add_device(first)) {
        return 0;
    }
    /* A hub adds more devices to the end. */
    for (uint32_t i = 0; i < device_count; i++) {
        if (look_at_device(&devices[i], interface)) {
            return &devices[i];
        }
    }
    return 0;
}
