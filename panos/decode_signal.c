/* DecodeArg: the same procedures, but an error is signalled and not returned. From Panos 1.40,
   module 41 (13594 to 1376D). If the program deals with the error and goes on, it gets 0. */
#include "decode_arg.h"

/* Acorn: 13594 */
address_t DecodeArg_XDecodeInit(const char *keys, uint32_t key_count, const char *text,
                                uint32_t text_count)
{
    address_t arguments = NIL;
    result_t error = DecodeArg_DecodeInit(&arguments, keys, key_count, text, text_count);

    if (error < 0) {
        Handler_SystemSignal(error, 4);
    }
    return arguments;
}

/* Acorn: 135BB */
address_t DecodeArg_XArgumentInit(const char *keys, uint32_t key_count, bool with_input,
                                  bool with_output, const char *identity, uint32_t identity_count,
                                  address_t help)
{
    address_t arguments = NIL;
    result_t error = DecodeArg_ArgumentInit(&arguments, keys, key_count, with_input, with_output,
                                            identity, identity_count, help);

    if (error < 0) {
        Handler_SystemSignal(error, 7);
    }
    return arguments;
}

/* Acorn: 135EB */
uint32_t DecodeArg_XGetStateArg(const char *name, uint32_t count, address_t arguments)
{
    uint32_t state = 0;
    result_t error = DecodeArg_GetStateArg(&state, name, count, arguments);

    if (error < 0) {
        Handler_SystemSignal(error, 3);
    }
    return state;
}

/* Acorn: 1360F */
uint32_t DecodeArg_XGetPresence(const char *name, uint32_t count, address_t arguments)
{
    uint32_t present = 0;
    result_t error = DecodeArg_GetPresence(&present, name, count, arguments);

    if (error < 0) {
        Handler_SystemSignal(error, 3);
    }
    return present;
}

/* Returns the length. Acorn: 13633 */
uint32_t DecodeArg_XGetStringArg(char *value, uint32_t value_count, const char *name,
                                 uint32_t count, uint32_t index, address_t arguments)
{
    uint32_t length = 0;
    result_t error =
        DecodeArg_GetStringArg(value, value_count, &length, name, count, index, arguments);

    if (error < 0) {
        Handler_SystemSignal(error, 6);
    }
    return length;
}

/* Returns the length. Acorn: 13663 */
uint32_t DecodeArg_XGetFileArg(char *value, uint32_t value_count,
                               struct directory_information *information, const char *name,
                               uint32_t count, uint32_t index, address_t arguments)
{
    uint32_t length = 0;
    result_t error = DecodeArg_GetFileArg(value, value_count, &length, information, name, count,
                                          index, arguments);

    if (error < 0) {
        Handler_SystemSignal(error, 7);
    }
    return length;
}

/* Acorn: 13693 */
uint32_t DecodeArg_XGetBooleanArg(const char *name, uint32_t count, uint32_t index,
                                  address_t arguments)
{
    uint32_t value = 0;
    result_t error = DecodeArg_GetBooleanArg(&value, name, count, index, arguments);

    if (error < 0) {
        Handler_SystemSignal(error, 4);
    }
    return value;
}

/* Acorn: 136BA */
int32_t DecodeArg_XGetIntegerArg(const char *name, uint32_t count, uint32_t index,
                                 address_t arguments)
{
    int32_t value = 0;
    result_t error = DecodeArg_GetIntegerArg(&value, name, count, index, arguments);

    if (error < 0) {
        Handler_SystemSignal(error, 4);
    }
    return value;
}

/* Acorn: 136E1 */
uint32_t DecodeArg_XGetCardinalArg(const char *name, uint32_t count, uint32_t index,
                                   address_t arguments)
{
    uint32_t value = 0;
    result_t error = DecodeArg_GetCardinalArg(&value, name, count, index, arguments);

    if (error < 0) {
        Handler_SystemSignal(error, 4);
    }
    return value;
}

/* Acorn: 13708 */
uint32_t DecodeArg_XGetNumberOfValues(const char *name, uint32_t count, address_t arguments)
{
    uint32_t number = 0;
    result_t error = DecodeArg_GetNumberOfValues(&number, name, count, arguments);

    if (error < 0) {
        Handler_SystemSignal(error, 3);
    }
    return number;
}

/* Returns the length. Acorn: 1372C */
uint32_t DecodeArg_XSubstitute(char *result, uint32_t result_count, const char *text,
                               uint32_t count, address_t arguments)
{
    uint32_t length = 0;
    result_t error = DecodeArg_Substitute(result, result_count, &length, text, count, arguments);

    if (error < 0) {
        Handler_SystemSignal(error, 5);
    }
    return length;
}

/* Acorn: 13756 */
void DecodeArg_XDecodeEnd(address_t arguments)
{
    result_t error = DecodeArg_DecodeEnd(arguments);

    if (error < 0) {
        Handler_SystemSignal(error, 1);
    }
}
