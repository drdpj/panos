/* Error: numbers for errors, and the information that is kept with them. From Panos 1.40, module 4
   (001B0 to 00B5B). error_text.c has the texts of messages, and error_message.c makes a message.

   Information is a piece of text that belongs to one error, such as the name of a file that isn't
   there. The last five are kept. Which one belongs to an error is in the error's number, in bits
   28 to 30: 1 to 5, or 7 for none. */
#include "error_private.h"

enum {
    MOST_KEPT = 5,
    NOTHING_KEPT = 7,
    INDEX_SHIFT = 28,
    INDEX_BITS = 7 << INDEX_SHIFT,
    INTERFACE_BITS = 0xFF << 20, /* the facility that the program called */
    BBC_TEXT_SIZE = 100,
};

struct information {
    result_t error; /* without the bits for the interface, which may change on the way */
    address_t text; /* a string in the heap, or NIL */
};

static struct information kept[MOST_KEPT];
static uint32_t next_index = 1; /* where the next information will go, from 1 */

/* An error of Error's own. The name is ours. Acorn: 00549 */
static result_t own_error(uint32_t code)
{
    return Error_WithText(FACILITY_ERROR, code, "", 1);
}

/* Changes which information belongs to an error. */
static result_t set_index(result_t error, uint32_t index)
{
    return (result_t)(((uint32_t)error & ~(uint32_t)INDEX_BITS) | index << INDEX_SHIFT);
}

/* ---- Making errors ---- */

/* Makes an error from the last one that the BBC Micro reported. The information is the BBC Micro's
   own message and then, if there is any, more text. */
static result_t keep_bbc_text(result_t error, const char *more, uint32_t more_count)
{
    char text[BBC_TEXT_SIZE];
    uint32_t length = Machine_LastError(text, sizeof text);
    uint32_t more_length = String_LengthC(more, more_count);

    if (length < sizeof text) {
        text[length] = 0;
    }
    if (more_length != 0 && length <= sizeof text - 2) {
        text[length] = ':';
        text[length + 1] = ' ';
        length += 2;
        for (uint32_t i = 0; i < more_length && more[i] != 0 && length < sizeof text; i++) {
            text[length] = more[i];
            length++;
        }
        if (length < sizeof text) {
            text[length] = 0;
        }
    }
    return Error_SetErrorInformation(error, text, sizeof text);
}

/* Returns the number for an error. If the text isn't empty, it is kept as the error's information.
   The name is ours. Acorn: 003D0 */
result_t Error_WithText(uint32_t facility, uint32_t code, const char *text, uint32_t count)
{
    result_t error = PANOS_ERROR(facility, code);

    if (facility == FACILITY_BBC) {
        return keep_bbc_text(error, text, count);
    }
    if (text[0] == 0) {
        return error;
    }
    return Error_SetErrorInformation(error, text, count);
}

/* Makes an error from one of the BBC Micro's, with more text for its message. The name is ours.
   Acorn: 004DB */
result_t Error_FromBBCWithText(uint32_t bbc_error, const char *text, uint32_t count)
{
    return Error_WithText(FACILITY_BBC, bbc_error & 0xFF, text, count);
}

/* The name is ours. 0.12 called it BBCError. Acorn: 004F9 */
result_t Error_FromBBC(uint32_t bbc_error)
{
    return Error_FromBBCWithText(bbc_error, "", 1);
}

/* ---- Information ---- */

/* Keeps a text as an error's information, in place of the oldest. Returns the error with its new
   number. If the text is empty, or the heap is full, nothing is kept. Acorn: 00A5E */
result_t Error_SetErrorInformation(result_t error, const char *text, uint32_t count)
{
    uint32_t length = String_LengthC(text, count);
    address_t address;

    if (length == 0 || Store_SystemAllocate(&address, (int32_t)(length + 1)) < 0) {
        return set_index(error, NOTHING_KEPT);
    }
    char *copy = AT(address);
    for (uint32_t i = 0; i < length; i++) {
        copy[i] = text[i];
    }
    copy[length] = 0;

    struct information *place = &kept[next_index - 1];
    if (place->text != NIL) {
        Store_SystemDeallocate(place->text);
    }
    error = set_index(error, next_index);
    place->text = address;
    place->error = error & ~INTERFACE_BITS;
    next_index = (next_index % MOST_KEPT) + 1;
    return error;
}

/* Finds an error's information. Sets *text to it, or to null if it has been replaced by another's.
   Fails if this isn't an error, or never had any information. The name is ours. Acorn: 005FA */
result_t Error_FindInformation(result_t error, const char **text)
{
    uint32_t index = ((uint32_t)error & INDEX_BITS) >> INDEX_SHIFT;

    *text = 0;
    if (error >= 0) {
        return own_error(ERROR_NOT_AN_ERROR);
    }
    if (index < 1 || index > MOST_KEPT) {
        return own_error(ERROR_NO_INFORMATION);
    }
    const struct information *place = &kept[index - 1];
    if (place->error == (error & ~INTERFACE_BITS) && place->text != NIL) {
        *text = AT(place->text);
    }
    return 0;
}

/* Forgets all information. "dispose" is false only when Panos starts, as then there is nothing to
   give back. Acorn: 00AFE */
static void forget_all(bool dispose)
{
    for (int i = 0; i < MOST_KEPT; i++) {
        kept[i].error = 0;
        if (dispose && kept[i].text != NIL) {
            Store_SystemDeallocate(kept[i].text);
        }
        kept[i].text = NIL;
    }
    next_index = 1;
}

/* Acorn: 00B34 */
void Error_ClearErrorInformationCache(void)
{
    forget_all(true);
}

/* Must be called before any error happens. The name is ours. Acorn: 00B3F */
void Error_Initialise(void)
{
    forget_all(false);
}
