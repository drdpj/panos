/* Handler: reporting an error that no program dealt with. From Panos 1.40, module 32 (0C912 to
   0CCE1). */
#include "handler_private.h"

enum {
    NAME_COUNT = 32,
    MESSAGE_COUNT = 128,
    FACILITY_BITS = 0x0FF00000,
};

/* The parts of an error's message. */
struct message {
    char facility[NAME_COUNT];
    char interface[NAME_COUNT];
    char text[MESSAGE_COUNT];
};

static result_t get_parts(result_t error, struct message *message)
{
    uint32_t length;

    return Error_GetErrorMessage(message->facility, NAME_COUNT, &length, message->interface,
                                 NAME_COUNT, &length, message->text, MESSAGE_COUNT, &length, error);
}

/* Gets an error's message. If that gives another error, gets the message of that. Acorn: 0C912 */
static void get_message(result_t error, struct message *message)
{
    static const char unknown[] = "Unknown error";
    result_t result = get_parts(error, message);

    if (result < 0 && get_parts(result, message) < 0) {
        String_CopyCC(unknown, sizeof unknown - 1, message->text, MESSAGE_COUNT);
        message->interface[0] = 0;
        message->facility[0] = 0;
    }
}

/* ---- Registers ---- */

/* Writes one bit of the PSR. Acorn: 0C9BD */
static void write_flag(const struct environment *place, char name, uint32_t bit)
{
    ErrorOutput_Char(' ');
    ErrorOutput_Char(name);
    ErrorOutput_Char('=');
    ErrorOutput_Char((place->psr >> bit & 1) != 0 ? '1' : '0');
}

/* Writes a part of the floating point status register. Acorn: 0C9F9 */
static void write_fsr_part(const struct environment *place, const char *name, uint32_t low,
                           uint32_t high)
{
    uint32_t bits = high - low + 1;

    ErrorOutput_Char(' ');
    ErrorOutput_Text(name, String_LengthS(name));
    ErrorOutput_Char('=');
    ErrorOutput_Hex(place->fsr >> low & ((1u << bits) - 1), ((high - low) / 4) + 1);
}

/* Writes eight registers on two lines. */
static void write_eight(char kind, const uint32_t *values)
{
    for (uint32_t i = 0; i < 8; i++) {
        const char name[] = {' ', ' ', ' ', ' ', kind};

        ErrorOutput_Text(name, sizeof name);
        ErrorOutput_Char((char)('0' + i));
        ERROR_OUTPUT(":  ");
        ErrorOutput_Hex(values[i], 8);
        if (i % 4 == 3) {
            ErrorOutput_Line();
        }
    }
}

static void write_flags(const struct environment *place)
{
    static const struct {
        char name;
        uint8_t bit;
    } flags[] = {{'P', 10}, {'N', 7}, {'Z', 6}, {'F', 5}, {'L', 2}, {'T', 1}, {'C', 0}};

    ERROR_OUTPUT("    PSR:");
    for (uint32_t i = 0; i < sizeof flags / sizeof *flags; i++) {
        write_flag(place, flags[i].name, flags[i].bit);
    }
    ErrorOutput_Line();
}

static void write_fsr(const struct environment *place)
{
    ERROR_OUTPUT("    FSR:");
    write_fsr_part(place, "TT", 0, 2);
    write_fsr_part(place, "UEN", 3, 3);
    write_fsr_part(place, "UF", 4, 4);
    write_fsr_part(place, "IEN", 5, 5);
    write_fsr_part(place, "IF", 6, 6);
    write_fsr_part(place, "RM", 7, 8);
    write_fsr_part(place, "SWF", 9, 15);
}

/* Acorn: 0CA3C */
static void write_registers(const struct environment *place)
{
    ERROR_OUTPUT("Registers (in hexadecimal):");
    ErrorOutput_Line();
    ErrorOutput_Line();
    ERROR_OUTPUT("    PC:  ");
    ErrorOutput_Hex(place->pc, 8);
    ERROR_OUTPUT("    MOD:     ");
    ErrorOutput_Hex(place->module, 4);
    ERROR_OUTPUT("    SP:  ");
    ErrorOutput_Hex(place->sp, 8);
    ERROR_OUTPUT("    FP:  ");
    ErrorOutput_Hex(place->fp, 8);
    ErrorOutput_Line();
    write_eight('R', place->r);
    write_flags(place);
    write_eight('F', place->f);
    write_fsr(place);
    ErrorOutput_Line();
    ErrorOutput_Line();
}

/* ---- The report ---- */

static void write_message(result_t error)
{
    struct message message;

    get_message(error, &message);
    ERROR_OUTPUT("*** Exception: ");
    ErrorOutput_Text(message.text, MESSAGE_COUNT);
    ErrorOutput_Line();
    if (message.facility[0] == 0) {
        return;
    }
    ERROR_OUTPUT("*** Detecting facility: ");
    ErrorOutput_Text(message.facility, NAME_COUNT);
    if (message.interface[0] != 0 &&
        !String_EqualNoCaseCC(message.interface, NAME_COUNT, message.facility, NAME_COUNT)) {
        ERROR_OUTPUT("   Interface facility: ");
        ErrorOutput_Text(message.interface, NAME_COUNT);
    }
    ErrorOutput_Line();
}

/* Reports an error. For one of the processor's own, writes the registers too. A number that isn't
   negative came from the program, and only it knows what it means. Returns false if there is no
   error stream. Acorn: 0CC06 */
bool Handler_Report(result_t error, const struct environment *cause)
{
    if (!ErrorOutput_Start()) {
        return false;
    }
    if (error >= 0) {
        ERROR_OUTPUT("Untrapped user signal, code = ");
        ErrorOutput_Number((uint32_t)error, 8);
        ErrorOutput_Line();
        return true;
    }
    write_message(error);
    if (((uint32_t)error & FACILITY_BITS) == 0) {
        write_registers(cause);
    }
    return true;
}
