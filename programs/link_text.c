/* Panos's procedures for numbers, messages and names. link.h explains these files. */
#include "link.h"
#include "../panos/panos.h"
#include "../panos/wild.h"

/* ---- Convert ---- */

VALUE(string_to_integer, Convert_StringToInteger(P(0), P(1), a[2]))
VALUE(x_string_to_integer, Convert_XStringToInteger(P(0), a[1]))
VALUE(string_to_cardinal, Convert_StringToCardinal(P(0), P(1), a[2]))
VALUE(x_string_to_cardinal, Convert_XStringToCardinal(P(0), a[1]))
VALUE(integer_to_string, Convert_IntegerToString(P(0), a[1], P(2), (int32_t)a[3], a[4]))
VALUE(x_integer_to_string, Convert_XIntegerToString(P(0), a[1], (int32_t)a[2], a[3]))
VALUE(cardinal_to_string, Convert_CardinalToString(P(0), a[1], P(2), a[3], a[4]))
VALUE(x_cardinal_to_string, Convert_XCardinalToString(P(0), a[1], a[2], a[3]))
VALUE(boolean_to_string, Convert_BooleanToString(P(0), a[1], P(2), a[3]))
VALUE(x_boolean_to_string, Convert_XBooleanToString(P(0), a[1], a[2]))
VALUE(string_to_boolean, Convert_StringToBoolean(P(0), P(1), a[2]))
VALUE(x_string_to_boolean, Convert_XStringToBoolean(P(0), a[1]))

static const struct link_procedure convert_procedures[] = {
    {"StringToInteger", {string_to_integer, 3}, {x_string_to_integer, 2}},
    {"StringToCardinal", {string_to_cardinal, 3}, {x_string_to_cardinal, 2}},
    {"IntegerToString", {integer_to_string, 5}, {x_integer_to_string, 4}},
    {"CardinalToString", {cardinal_to_string, 5}, {x_cardinal_to_string, 4}},
    {"BooleanToString", {boolean_to_string, 4}, {x_boolean_to_string, 3}},
    {"StringToBoolean", {string_to_boolean, 3}, {x_string_to_boolean, 2}},
};

/* ---- Error ---- */

VALUE(get_error_message,
      Error_GetErrorMessage(P(0), a[1], P(2), P(3), a[4], P(5), P(6), a[7], P(8), (int32_t)a[9]))
VALUE(x_get_error_message,
      Error_XGetErrorMessage(P(0), a[1], P(2), a[3], P(4), P(5), a[6], P(7), (int32_t)a[8]))
VALUE(set_error_information, Error_SetErrorInformation((int32_t)a[0], P(1), a[2]))
VALUE(get_error_information, Error_GetErrorInformation(P(0), a[1], P(2), (int32_t)a[3]))
VALUE(x_get_error_information, Error_XGetErrorInformation(P(0), a[1], (int32_t)a[2]))
ACTION(clear_error_information_cache, Error_ClearErrorInformationCache())

static const struct link_procedure error_procedures[] = {
    {"GetErrorMessage", {get_error_message, 10}, {x_get_error_message, 9}},
    {"SetErrorInformation", {set_error_information, 3}, {set_error_information, 3}},
    {"GetErrorInformation", {get_error_information, 4}, {x_get_error_information, 3}},
    {
        "ClearErrorInformationCache",
        {clear_error_information_cache, 0},
        {clear_error_information_cache, 0},
    },
};

/* ---- GlobalString ---- */

VALUE(set_global_string, GlobalString_SetGlobalString(P(0), a[1], P(2), a[3]))
ACTION(x_set_global_string, GlobalString_XSetGlobalString(P(0), a[1], P(2), a[3]))
VALUE(get_global_string, GlobalString_GetGlobalString(P(0), a[1], P(2), P(3), a[4]))
VALUE(x_get_global_string, GlobalString_XGetGlobalString(P(0), a[1], P(2), a[3]))
VALUE(delete_global_string, GlobalString_DeleteGlobalString(P(0), a[1]))
ACTION(x_delete_global_string, GlobalString_XDeleteGlobalString(P(0), a[1]))
VALUE(get_global_string_name, GlobalString_GetGlobalStringName(P(0), a[1], P(2), a[3]))
ACTION(x_get_global_string_name, GlobalString_XGetGlobalStringName(P(0), a[1], P(2), a[3]))

static const struct link_procedure globalstring_procedures[] = {
    {"SetGlobalString", {set_global_string, 4}, {x_set_global_string, 4}},
    {"GetGlobalString", {get_global_string, 5}, {x_get_global_string, 4}},
    {"DeleteGlobalString", {delete_global_string, 2}, {x_delete_global_string, 2}},
    {"GetGlobalStringName", {get_global_string_name, 4}, {x_get_global_string_name, 4}},
};

/* ---- Wild ---- */

VALUE(match, Wild_Match(P(0), P(1), a[2], P(3), a[4]))
VALUE(x_match, Wild_XMatch(P(0), a[1], P(2), a[3]))
VALUE(replace, Wild_Replace(P(0), a[1], P(2), P(3), a[4], P(5), a[6], P(7), a[8]))
VALUE(x_replace, Wild_XReplace(P(0), a[1], P(2), a[3], P(4), a[5], P(6), a[7]))

static const struct link_procedure wild_procedures[] = {
    {"Match", {match, 5}, {x_match, 4}},
    {"Replace", {replace, 9}, {x_replace, 8}},
};

static const struct link_module modules[] = {
    LINK_MODULE("Convert", convert_procedures),
    LINK_MODULE("Error", error_procedures),
    LINK_MODULE("GlobalString", globalstring_procedures),
    LINK_MODULE("Wild", wild_procedures),
};

const struct link_file link_text = LINK_FILE(modules);
