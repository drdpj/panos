/* Panos's procedures for a program's arguments. link.h explains these files. */
#include "link.h"
#include "../panos/decode_arg.h"

/* ---- DecodeArg ---- */

VALUE(argument_init,
      DecodeArg_ArgumentInit(P(0), P(1), a[2], a[3] != 0, a[4] != 0, P(5), a[6], a[7]))
VALUE(x_argument_init, DecodeArg_XArgumentInit(P(0), a[1], a[2] != 0, a[3] != 0, P(4), a[5], a[6]))
VALUE(decode_init, DecodeArg_DecodeInit(P(0), P(1), a[2], P(3), a[4]))
VALUE(x_decode_init, DecodeArg_XDecodeInit(P(0), a[1], P(2), a[3]))
VALUE(get_string_arg, DecodeArg_GetStringArg(P(0), a[1], P(2), P(3), a[4], a[5], a[6]))
VALUE(x_get_string_arg, DecodeArg_XGetStringArg(P(0), a[1], P(2), a[3], a[4], a[5]))
VALUE(get_file_arg, DecodeArg_GetFileArg(P(0), a[1], P(2), P(3), P(4), a[5], a[6], a[7]))
VALUE(x_get_file_arg, DecodeArg_XGetFileArg(P(0), a[1], P(2), P(3), a[4], a[5], a[6]))
VALUE(get_state_arg, DecodeArg_GetStateArg(P(0), P(1), a[2], a[3]))
VALUE(x_get_state_arg, DecodeArg_XGetStateArg(P(0), a[1], a[2]))
VALUE(get_boolean_arg, DecodeArg_GetBooleanArg(P(0), P(1), a[2], a[3], a[4]))
VALUE(x_get_boolean_arg, DecodeArg_XGetBooleanArg(P(0), a[1], a[2], a[3]))
VALUE(get_integer_arg, DecodeArg_GetIntegerArg(P(0), P(1), a[2], a[3], a[4]))
VALUE(x_get_integer_arg, DecodeArg_XGetIntegerArg(P(0), a[1], a[2], a[3]))
VALUE(get_cardinal_arg, DecodeArg_GetCardinalArg(P(0), P(1), a[2], a[3], a[4]))
VALUE(x_get_cardinal_arg, DecodeArg_XGetCardinalArg(P(0), a[1], a[2], a[3]))
VALUE(get_number_of_values, DecodeArg_GetNumberOfValues(P(0), P(1), a[2], a[3]))
VALUE(x_get_number_of_values, DecodeArg_XGetNumberOfValues(P(0), a[1], a[2]))
VALUE(get_presence, DecodeArg_GetPresence(P(0), P(1), a[2], a[3]))
VALUE(x_get_presence, DecodeArg_XGetPresence(P(0), a[1], a[2]))
VALUE(substitute, DecodeArg_Substitute(P(0), a[1], P(2), P(3), a[4], a[5]))
VALUE(x_substitute, DecodeArg_XSubstitute(P(0), a[1], P(2), a[3], a[4]))
VALUE(decode_end, DecodeArg_DecodeEnd(a[0]))
ACTION(x_decode_end, DecodeArg_XDecodeEnd(a[0]))

static const struct link_procedure decodearg_procedures[] = {
    {"ArgumentInit", {argument_init, 8}, {x_argument_init, 7}},
    {"DecodeInit", {decode_init, 5}, {x_decode_init, 4}},
    {"GetStringArg", {get_string_arg, 7}, {x_get_string_arg, 6}},
    {"GetFileArg", {get_file_arg, 8}, {x_get_file_arg, 7}},
    {"GetStateArg", {get_state_arg, 4}, {x_get_state_arg, 3}},
    {"GetBooleanArg", {get_boolean_arg, 5}, {x_get_boolean_arg, 4}},
    {"GetIntegerArg", {get_integer_arg, 5}, {x_get_integer_arg, 4}},
    {"GetCardinalArg", {get_cardinal_arg, 5}, {x_get_cardinal_arg, 4}},
    {"GetNumberOfValues", {get_number_of_values, 4}, {x_get_number_of_values, 3}},
    {"GetPresence", {get_presence, 4}, {x_get_presence, 3}},
    {"Substitute", {substitute, 6}, {x_substitute, 5}},
    {"DecodeEnd", {decode_end, 1}, {x_decode_end, 1}},
};

static const struct link_module modules[] = {
    LINK_MODULE("DecodeArg", decodearg_procedures),
};

const struct link_file link_arguments = LINK_FILE(modules);
