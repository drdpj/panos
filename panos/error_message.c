/* Error: making the message for an error. From Panos 1.40, module 4. */
#include "error_private.h"

enum {
    ERROR_CODE_BITS = 0x1FF,
    MOST_FACILITIES = 21,
    USER_FACILITY = 255, /* a program's own errors have this */
    X_GET_ERROR_INFORMATION_ARGUMENTS = 3,
    X_GET_ERROR_MESSAGE_ARGUMENTS = 9,
};

/* The names of the facilities, by number. */
static const char *const facility_names[MOST_FACILITIES] = {
    "32000",     "Convert", "Store",        "IO",      "Loader", "Random", "Time",
    "Exception", "Event",   "GlobalString", "Control", 0,        "BBC",    "KeyString",
    "Parameter", "File",    "Panos",        "Command", "Error",  "Wild",   "User",
};

static const char unknown[] = "<unknown>";

/* The message that is being made. */
struct message {
    char *text;
    uint32_t count;
    uint32_t *length;
};

/* ---- Copying ---- */

/* Copies as much of a text as there is room for, and says how much that is. It ends with a zero
   byte if there is room for that too. Acorn: 005BE */
static void copy_part(const char *from, uint32_t length, char *to, uint32_t to_count,
                      uint32_t *copied)
{
    if (length > to_count) {
        length = to_count;
    }
    for (uint32_t i = 0; i < length; i++) {
        to[i] = from[i];
    }
    if (length < to_count) {
        to[length] = 0;
    }
    *copied = length;
}

/* Adds a character to a message. It is lost if there is no room.
   FAULT: for an array of no elements, "count - 1" wraps round, so everything is written after it.
   Acorn: 006EE */
static void put(const struct message *message, char c)
{
    if (*message->length <= message->count - 1) {
        message->text[*message->length] = c;
        ++*message->length;
    }
}

/* ---- Facilities ---- */

/* Takes a facility's number from an error. All those that aren't known become one number. Acorn:
 * 006C6, 0324C */
static uint32_t facility_at(result_t error, int shift)
{
    uint32_t facility = (uint32_t)error >> shift & 0xFF;

    if (facility == USER_FACILITY) {
        return FACILITY_USER;
    }
    return facility < MOST_FACILITIES ? facility : MOST_FACILITIES;
}

/* Acorn: 0071B */
static void copy_facility_name(uint32_t number, char *to, uint32_t count, uint32_t *copied)
{
    const char *name = number < MOST_FACILITIES ? facility_names[number] : 0;

    if (!name) {
        name = unknown;
    }
    copy_part(name, String_LengthS(name), to, count, copied);
}

/* ---- Messages ---- */

/* Makes the message for an error that has no text, such as "Error 16_1F". Acorn: part of 00854,
   and 0050C */
static void copy_code(uint32_t code, char *to, uint32_t count, uint32_t *copied)
{
    char text[24] = "Error ";
    char number[11];
    uint32_t length;

    Convert_CardinalToString(number, sizeof number, &length, code, 16);
    String_ConcatCC(text, sizeof text, number, sizeof number, text, sizeof text);
    copy_part(text, String_LengthC(text, sizeof text), to, count, copied);
}

/* Adds the next piece of an error's information. Returns the rest, after any '%'. */
static const char *put_information(const struct message *message, const char *information)
{
    if (*information == 0 || *information == '%') {
        for (const char *c = unknown; *c; c++) {
            put(message, *c);
        }
    }
    while (*information != 0 && *information != '%') {
        put(message, *information);
        information++;
    }
    return *information == '%' ? information + 1 : information;
}

/* Fills in a text. Each '%' in it is replaced by a piece of the error's information.
   FAULT: '%' also divides the information, for a text that needs two pieces. No text does. So a
   name that has a '%' in it is cut short there in the message. Acorn: part of 00854 */
static void fill_in(const struct message *message, const uint8_t *text, result_t error)
{
    const char *information;

    if (Error_FindInformation(error, &information) < 0 || !information) {
        information = "";
    }
    *message->length = 0;
    for (uint32_t i = 1; i <= text[0]; i++) {
        if (text[i] == '%') {
            information = put_information(message, information);
        } else {
            put(message, (char)text[i]);
        }
    }
    if (*message->length <= message->count - 1) {
        message->text[*message->length] = 0;
    }
}

/* Gets what to tell the user about an error: the facility that found it, the one that the program
   called, and the message. Each is cut short if its array is too small. This never fails: 0.12 gave
   an error for a number that isn't one. Acorn: 00854 */
result_t Error_GetErrorMessage(char *facility, uint32_t facility_count, uint32_t *facility_length,
                               char *interface, uint32_t interface_count,
                               uint32_t *interface_length, char *message, uint32_t message_count,
                               uint32_t *message_length, result_t error)
{
    uint32_t found_by = facility_at(error, 12);
    uint32_t called = facility_at(error, 20);
    uint32_t code = (uint32_t)error & ERROR_CODE_BITS;
    /* Panos's own errors can happen in any facility, so it is the other one that helps. */
    uint32_t named = found_by == FACILITY_PANOS ? called : found_by;

    copy_facility_name(named, facility, facility_count, facility_length);
    copy_facility_name(called, interface, interface_count, interface_length);

    const uint8_t *text = Error_FindText(found_by, code);
    if (text) {
        const struct message whole = {message, message_count, message_length};

        fill_in(&whole, text, error);
    } else {
        copy_code(code, message, message_count, message_length);
    }
    return 0;
}

/* Gets only the information that is kept with an error. If there was some, but others have replaced
   it, the text is empty and the result is still 0. Acorn: 0065E */
result_t Error_GetErrorInformation(char *text, uint32_t count, uint32_t *length, result_t error)
{
    const char *information;
    result_t result = Error_FindInformation(error, &information);

    if (result < 0 || !information) {
        text[0] = 0;
        *length = 0;
    } else {
        copy_part(information, String_LengthS(information), text, count, length);
    }
    return result;
}

/* ---- The same, but an error is signalled and not returned ---- */

/* Returns the length. Acorn: 006A2 */
uint32_t Error_XGetErrorInformation(char *text, uint32_t count, result_t error)
{
    uint32_t length = 0;
    result_t result = Error_GetErrorInformation(text, count, &length, error);

    if (result < 0) {
        Handler_SystemSignal(result, X_GET_ERROR_INFORMATION_ARGUMENTS);
    }
    return length;
}

/* Returns the length of the facility's name. Acorn: 00A24 */
uint32_t Error_XGetErrorMessage(char *facility, uint32_t facility_count, char *interface,
                                uint32_t interface_count, uint32_t *interface_length, char *message,
                                uint32_t message_count, uint32_t *message_length, result_t error)
{
    uint32_t facility_length = 0;
    result_t result = Error_GetErrorMessage(facility, facility_count, &facility_length, interface,
                                            interface_count, interface_length, message,
                                            message_count, message_length, error);

    if (result < 0) {
        Handler_SystemSignal(result, X_GET_ERROR_MESSAGE_ARGUMENTS);
    }
    return facility_length;
}
