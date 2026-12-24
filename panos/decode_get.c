/* DecodeArg: giving the values to the program. From Panos 1.40, module 35 (0E829 to 0E904, and
   1037B to 105ED). */
#include "decode_private.h"

/* Gets a value. If it is one that was wrong, returns its error, with the information that was kept.
   DIFFERENT: for its own errors, such as a name that isn't an argument, the original changes the
   information too, to whatever is at an address that it never set. Here they keep their own.
   Acorn: 0E829 */
static result_t get_value(uint32_t *content, struct directory_information *information,
                          uint32_t types, const char *name, uint32_t count, uint32_t index,
                          address_t arguments)
{
    address_t address = NIL;
    result_t result = Decode_FindArgument(arguments, name, count, types, &address);

    if (result != 0) {
        return result;
    }
    if (index == 0) {
        return Decode_KeyError(DECODE_INDEX_ZERO, "", 1);
    }
    const struct keyword *keyword = Decode_Keyword(address);
    if (index > keyword->quantity) {
        return Decode_KeyError(DECODE_INDEX_TOO_HIGH, "", 1);
    }
    const struct value *value = (const struct value *)AT(keyword->values) + (index - 1);
    if (information && keyword->type == ARGUMENT_FILE) {
        *information = ((const struct directory_information *)AT(keyword->files))[index - 1];
    }
    if (value->error < 0) {
        return Error_SetErrorInformation(value->error, Decode_Text(value->content), ANY_COUNT);
    }
    *content = value->content;
    return 0;
}

/* Copies a string to a program's array, with a zero byte at the end if there is room.
   FAULT: for an array without any elements it writes that byte too. Acorn: 0E8A9 */
result_t Decode_GiveText(address_t string, char *value, uint32_t value_count, uint32_t *length)
{
    const char *text = Decode_Text(string);
    uint32_t text_length = String_LengthS(text);

    if (text_length > value_count) {
        return PANOS_BUFFER_ERROR(FACILITY_PARAMETER);
    }
    for (uint32_t i = 0; i < text_length; i++) {
        value[i] = text[i];
    }
    if (text_length < value_count || value_count == 0) {
        value[text_length] = 0;
    }
    *length = text_length;
    return 0;
}

/* Gets the value of an argument with option E, L or R, or with no type. For a pattern, each file
   that matches it is a value. Acorn: 103E0 */
result_t DecodeArg_GetStringArg(char *value, uint32_t value_count, uint32_t *length,
                                const char *name, uint32_t count, uint32_t index,
                                address_t arguments)
{
    uint32_t content = NIL;
    result_t result = get_value(&content, 0, TEXT_TYPES, name, count, index, arguments);

    return result < 0 ? result : Decode_GiveText(content, value, value_count, length);
}

/* The same for option E only, with what is known about the file. Acorn: 1037B */
result_t DecodeArg_GetFileArg(char *value, uint32_t value_count, uint32_t *length,
                              struct directory_information *information, const char *name,
                              uint32_t count, uint32_t index, address_t arguments)
{
    uint32_t content = NIL;
    result_t result =
        get_value(&content, information, 1 << ARGUMENT_FILE, name, count, index, arguments);

    return result < 0 ? result : Decode_GiveText(content, value, value_count, length);
}

/* Acorn: 10495 */
result_t DecodeArg_GetIntegerArg(int32_t *value, const char *name, uint32_t count, uint32_t index,
                                 address_t arguments)
{
    return get_value((uint32_t *)value, 0, 1 << ARGUMENT_INTEGER, name, count, index, arguments);
}

/* Acorn: 104F5 */
result_t DecodeArg_GetCardinalArg(uint32_t *value, const char *name, uint32_t count, uint32_t index,
                                  address_t arguments)
{
    return get_value(value, 0, 1 << ARGUMENT_CARDINAL, name, count, index, arguments);
}

/* Acorn: 10555 */
result_t DecodeArg_GetBooleanArg(uint32_t *value, const char *name, uint32_t count, uint32_t index,
                                 address_t arguments)
{
    return get_value(value, 0, 1 << ARGUMENT_BOOLEAN, name, count, index, arguments);
}

/* ---- About a keyword of any type ---- */

/* Was its name given? Acorn: 10470 */
result_t DecodeArg_GetPresence(uint32_t *present, const char *name, uint32_t count,
                               address_t arguments)
{
    address_t keyword = NIL;
    result_t result = Decode_FindArgument(arguments, name, count, ALL_TYPES, &keyword);

    if (result >= 0) {
        *present = Decode_Keyword(keyword)->present;
    }
    return result;
}

/* Was its name given without "no"? Acorn: 1044B */
result_t DecodeArg_GetStateArg(uint32_t *state, const char *name, uint32_t count,
                               address_t arguments)
{
    address_t keyword = NIL;
    result_t result = Decode_FindArgument(arguments, name, count, ALL_TYPES, &keyword);

    if (result >= 0) {
        *state = Decode_Keyword(keyword)->state;
    }
    return result;
}

/* Those of a pattern for files are counted one by one. Acorn: 105B7 */
result_t DecodeArg_GetNumberOfValues(uint32_t *number, const char *name, uint32_t count,
                                     address_t arguments)
{
    address_t keyword = NIL;
    result_t result = Decode_FindArgument(arguments, name, count, ALL_TYPES, &keyword);

    if (result >= 0) {
        const struct keyword *found = Decode_Keyword(keyword);

        *number = found->present != 0 && found->state == 0 ? 0 : found->quantity;
    }
    return result;
}
