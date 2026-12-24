/* Error: the texts of messages, from a file called "!PError". From Panos 1.40, module 4.

   Each line of the file is a message. It begins with four hexadecimal digits: two for the facility
   and two for the code. A line that begins with something else is a comment. A '%' in a message
   stands for the error's information.

   When it is loaded, each line is packed in place as the code, the facility, the length of the
   text, and the text, with one byte for each of the first three. */
#include "error_private.h"
#include "file.h"

enum {
    NUMBER_DIGITS = 4,
    LONGEST_TEXT = 255,
    PACKED_CODE = 0,
    PACKED_FACILITY = 1,
    PACKED_LENGTH = 2,
    PACKED_TEXT = 3,
    SMALLEST_SAVING = 16, /* not worth giving back to the heap */
};

/* Where the packing has got to. It never writes past what it has read. */
struct packer {
    uint8_t *bytes;
    uint32_t length; /* of the file */
    uint32_t from;
    uint32_t to;
};

static uint8_t *texts;
static uint32_t text_count;

/* ---- Loading ---- */

/* The name is ours. Acorn: 001B0 */
static void fail_to_start(const char *cause, uint32_t count)
{
    static const char module[] = "Error";

    Debug_InitialisationFails(module, sizeof module - 1, cause, count);
}

/* Panos can't go on without the texts, even if only one line is wrong. */
static void refuse_file(void)
{
    static const char cause[] = "Error text file has incorrect format";

    fail_to_start(cause, sizeof cause - 1);
}

/* The value of the next character as a hexadecimal digit, or -1 if it isn't one, or if there are
   no more. Acorn: 00228 */
static int32_t next_digit(const struct packer *packer)
{
    if (packer->from == packer->length) {
        return -1;
    }

    uint8_t c = packer->bytes[packer->from];
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    return -1;
}

static void put_byte(struct packer *packer, uint8_t byte)
{
    packer->bytes[packer->to] = byte;
    packer->to++;
}

/* Packs the four digits, of which the first is known to be there. */
static void pack_number(struct packer *packer)
{
    uint32_t number = 0;

    for (int i = 0; i < NUMBER_DIGITS; i++) {
        int32_t digit = next_digit(packer);

        if (digit < 0) {
            refuse_file();
        }
        number = (number << 4) + (uint32_t)digit;
        packer->from++;
    }
    put_byte(packer, (uint8_t)number);
    put_byte(packer, (uint8_t)(number >> 8));
}

/* Packs the rest of the line. */
static void pack_text(struct packer *packer)
{
    uint8_t *length_at = &packer->bytes[packer->to];
    uint32_t length = 0;

    packer->to++;
    while (packer->from < packer->length) {
        uint8_t c = packer->bytes[packer->from];

        packer->from++;
        if (c == '\n') {
            break;
        }
        length++;
        if (length > LONGEST_TEXT) {
            refuse_file();
        }
        put_byte(packer, c);
    }
    *length_at = (uint8_t)length;
}

static void skip_line(struct packer *packer)
{
    uint8_t c = 0;

    while (packer->from < packer->length && c != '\n') {
        c = packer->bytes[packer->from];
        packer->from++;
    }
}

/* Packs the whole file, and gives back the store that is left over. Acorn: 0027F */
static void pack(address_t address, uint32_t length)
{
    struct packer packer = {.bytes = AT(address), .length = length};

    text_count = 0;
    while (packer.from < length) {
        if (next_digit(&packer) >= 0) {
            pack_number(&packer);
            pack_text(&packer);
            text_count++;
        } else {
            skip_line(&packer);
        }
    }
    /* For a file of less than 16 bytes the subtraction wraps round. Then this is always done, but
       DeallocateTop leaves alone what is too small to use. */
    if (packer.to < length - SMALLEST_SAVING) {
        Store_SystemDeallocateTop(address, address + packer.to);
    }
}

/* Loads a file into the heap. Returns false if it can't.
   FAULT: if there was store for the file, but it could not be read, the store is not given back.
   Acorn: 001C5 */
static bool load_file(const char *name, uint32_t count, address_t *address, uint32_t *length)
{
    struct file_information information;
    struct time_stamp date;

    if (File_GetFileInformation(&information, &date, name, count) < 0) {
        return false;
    }
    *length = information.length;
    if (Store_SystemAllocate(address, (int32_t)*length) < 0) {
        return false;
    }
    return File_LoadFile(name, count, *length, *address) >= 0;
}

/* Loads the texts, from the current directory or else from the root of the disc. If there are none,
   Panos stops. The name is ours. Acorn: 00385 */
void Error_LoadTexts(void)
{
    static const char cause[] = "Could not load error text file";
    address_t address = NIL;
    uint32_t length = 0;

    if (!load_file("!PError", 7, &address, &length) &&
        !load_file("$.!PError", 9, &address, &length)) {
        fail_to_start(cause, sizeof cause - 1);
    }
    texts = AT(address);
    pack(address, length);
}

/* ---- Finding ---- */

/* Finds the text for an error. Returns its length, in one byte, and then the text itself. If there
   is none, returns a null pointer. The name is ours.
   FAULT: a code has 9 bits, but only 8 are compared. So code 257 gets the text for code 1.
   Acorn: 00560 */
const uint8_t *Error_FindText(uint32_t facility, uint32_t code)
{
    static const uint8_t bbc_text[] = {1, '%'}; /* all of it is the information */
    const uint8_t *packed = texts;

    if (facility == FACILITY_PARAMETER) {
        facility = FACILITY_KEY_STRING; /* they have the same errors */
    }
    if (facility == FACILITY_BBC) {
        return bbc_text;
    }
    for (uint32_t i = 0; i < text_count; i++) {
        if (packed[PACKED_CODE] == (uint8_t)code && packed[PACKED_FACILITY] == (uint8_t)facility) {
            return packed + PACKED_LENGTH;
        }
        packed += PACKED_TEXT + packed[PACKED_LENGTH];
    }
    return 0;
}

/* Goes back to having no texts, as when Panos is loaded. Only the tests need this. */
void Error_ForgetTexts(void)
{
    text_count = 0;
}
