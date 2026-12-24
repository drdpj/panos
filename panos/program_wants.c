/* Program: what the user wants of every program, such as help. From Panos 1.40, module 37 (11381 to
   1152A). The arguments are from DecodeArg. If they don't say, a global string may. */
#include "decode_private.h"
#include "program.h"

enum {
    USUAL_VERBOSITY = 3,
    NUMBER_COUNT = 36,
};

/* Was this keyword given? Acorn: 11438 */
static bool is_present(const char *name, uint32_t count, address_t arguments)
{
    uint32_t present = 0;

    return DecodeArg_GetPresence(&present, name, count, arguments) >= 0 && present != 0;
}

static uint32_t state_of(const char *name, uint32_t count, address_t arguments)
{
    uint32_t state = 0;

    return DecodeArg_GetStateArg(&state, name, count, arguments) >= 0 ? state : 0;
}

/* Is something on, such as "Confirm"? If the arguments don't say, the global string
   "Program$Confirm" can be true or false. If there is none, it is "otherwise". Acorn: 11438 */
uint32_t Program_SwitchRequired(const char *name, uint32_t count, address_t arguments,
                                uint32_t otherwise)
{
    char text[DECODE_NAME_COUNT + 1];
    uint32_t length;
    uint32_t value;
    bool present = is_present(name, count, arguments);
    uint32_t state = state_of(name, count, arguments);

    if (present) {
        return state;
    }
    String_ConcatCC("Program$", 8, name, count, text, DECODE_NAME_COUNT);
    if (GlobalString_GetGlobalString(text, DECODE_NAME_COUNT, &length, text, DECODE_NAME_COUNT) <
        0) {
        return otherwise;
    }
    text[length] = 0;
    return Convert_StringToBoolean(&value, text, DECODE_NAME_COUNT) >= 0 ? value : otherwise;
}

/* Is this error the one with this code, or the one for both help and identity? */
static bool asks_for(result_t error, uint32_t code)
{
    return error == PANOS_ERROR(FACILITY_PARAMETER, code) ||
           error == PANOS_ERROR(FACILITY_PARAMETER, DECODE_HELP_AND_IDENTIFY);
}

/* Acorn: 114D5 */
bool Program_HelpRequired(address_t arguments, result_t error)
{
    return asks_for(error, DECODE_HELP) || Program_SwitchRequired("Help", 4, arguments, 0) != 0;
}

/* Should the program say which version it is? Acorn: 114FF */
bool Program_IdentifyRequired(address_t arguments, result_t error)
{
    return asks_for(error, DECODE_IDENTIFY) ||
           Program_SwitchRequired("Identify", 8, arguments, 0) != 0;
}

static uint32_t usual_verbosity(void)
{
    char text[NUMBER_COUNT];
    uint32_t length;
    uint32_t number;

    if (GlobalString_GetGlobalString(text, sizeof text, &length, "Program$Verbosity", 17) >= 0 &&
        Convert_StringToCardinal(&number, text, sizeof text) >= 0) {
        return number;
    }
    return USUAL_VERBOSITY;
}

/* How much should the program say? With "-noverbose" that is nothing. Acorn: 11381 */
uint32_t Program_VerbosityRequired(address_t arguments)
{
    static const char name[] = "Verbose";
    const uint32_t count = sizeof name - 1;
    uint32_t number;
    bool present = is_present(name, count, arguments);
    uint32_t state = state_of(name, count, arguments);

    if (!present) {
        return usual_verbosity();
    }
    if (state == 0) {
        return 0;
    }
    return DecodeArg_GetCardinalArg(&number, name, count, 1, arguments) >= 0 ? number
                                                                             : USUAL_VERBOSITY;
}

/* The same without any arguments. Acorn: 1142C */
uint32_t Program_Verbosity(void)
{
    return Program_VerbosityRequired(NIL);
}
