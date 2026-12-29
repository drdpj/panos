/* USB on the Pi, as far as a keyboard and a mouse need it. usb_transfer.c talks to the controller,
   usb.c starts it, and usb_device.c finds what is plugged in. */
#ifndef USB_H
#define USB_H

#include "pi.h"

enum usb_speed {
    USB_HIGH = 0,
    USB_FULL = 1,
    USB_LOW = 2,
};

struct usb_device {
    uint32_t address; /* 0 until it is given one */
    enum usb_speed speed;
    uint32_t packet_size; /* for control transfers */
    /* If it is slower than the bus that a hub is on, that hub passes things on to it. */
    bool is_passed_on;
    uint32_t hub;
    uint32_t hub_port;
};

/* What every control transfer begins with. */
struct usb_request {
    uint8_t type;
    uint8_t request;
    uint16_t value;
    uint16_t index;
    uint16_t length;
};

/* The first two parts of that together, for the ones used here. */
enum {
    USB_TO_US = 0x80,
    USB_ABOUT_INTERFACE = 0x01,
    USB_ABOUT_PORT = 0x03,
    USB_OF_CLASS = 0x20,
    USB_GET_STATUS = 0,
    USB_CLEAR_FEATURE = 1,
    USB_SET_FEATURE = 3,
    USB_SET_ADDRESS = 5,
    USB_GET_DESCRIPTOR = 6,
    USB_SET_CONFIGURATION = 9,
};

/* Sends a request, and moves its data to or from "data". Returns false if the device didn't
   answer. */
bool usb_control(const struct usb_device *device, const struct usb_request *request, void *data);

/* Starts the controller. Returns whether something is plugged in, and its speed. */
bool usb_start(enum usb_speed *speed);

/* A keyboard, a mouse, or something like them. One device can be several, as the receiver for a
   wireless keyboard and mouse is. */
struct usb_input {
    const struct usb_device *device;
    uint32_t interface;        /* which part of the device it is */
    uint32_t protocol;         /* enum usb_protocol */
    uint32_t description_size; /* of what says how its reports are laid out */
    uint32_t endpoint;         /* where its reports come from */
    uint32_t packet_size;
    bool is_odd; /* the next packet: they take turns */
};

/* What sends the simple reports that a PC's BIOS uses says so. */
enum usb_protocol {
    USB_OTHER = 0,
    USB_KEYBOARD = 1,
    USB_MOUSE = 2,
};

enum {
    USB_LONGEST_REPORT = 64,
};

/* Finds these, looking through hubs, and returns how many there are. They must be plugged in
   already. */
uint32_t usb_find_inputs(struct usb_input *inputs, uint32_t most);

/* Gets the next report, if there has been a change since the last. Returns its length, or 0. "to"
   has room for USB_LONGEST_REPORT. */
uint32_t usb_poll(struct usb_input *input, uint8_t *to);

#endif
