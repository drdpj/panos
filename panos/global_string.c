/* GlobalString: named strings that programs and the user can set, such as "CLI$Path". From Panos
   1.40, module 25 (0A758 to 0AED3). global_string_store.c is where they are kept.

   Names that begin with "SYS$" belong to Panos. They aren't in the store: their values are worked
   out when they are asked for. */
#include "global_string_private.h"

/* The errors. The names are ours. */
enum {
    GLOBAL_NOT_FOUND = 1,
    GLOBAL_CANT_SET = 2,
    GLOBAL_FULL = 3,
    GLOBAL_CANT_DELETE = 4,
};

enum {
    SPECIAL_SIZE = 32, /* room for the value of a name that belongs to Panos */
    X_DELETE_ARGUMENTS = 2,
    X_ARGUMENTS = 4, /* of each of the others that signal errors */
};

static const result_t BUFFER_TOO_SMALL = PANOS_BUFFER_ERROR(FACILITY_GLOBAL_STRING);

static const char time_name[] = "SYS$Time";
static const char date_name[] = "SYS$Date";
static const char version_name[] = "SYS$Version";
static const char panos_version[] = "1.4";

/* ---- Errors ---- */

/* Acorn: 0A80D */
static result_t own_error(uint32_t code)
{
    return Error_WithText(FACILITY_GLOBAL_STRING, code, "", 1);
}

/* Acorn: 0A824 */
static result_t name_error(uint32_t code, const char *name, uint32_t count)
{
    return Error_WithText(FACILITY_GLOBAL_STRING, code, name, count);
}

/* ---- Names that belong to Panos ---- */

/* Is this name one of Panos's own? Acorn: 0A927 */
static bool is_reserved(const char *name, uint32_t count)
{
    return GlobalString_BeginsWith(name, count, "SYS$");
}

/* A time or date is put in a new array, and this ends it. If the clock isn't set, it is "<unset>"
   instead. */
static void end_clock_text(result_t result, char *text, uint32_t length)
{
    if (result < 0) {
        String_CopySC("<unset>", text, SPECIAL_SIZE);
    } else {
        text[length] = 0;
    }
}

/* Works out the value of one of Panos's own names. Returns false if there is no such name. If the
   value doesn't fit, *length is 0. Acorn: 0AB4A */
static bool get_special(const char *name, uint32_t name_count, char *value, uint32_t count,
                        uint32_t *length)
{
    char text[SPECIAL_SIZE];
    uint32_t text_length = 0;

    *length = 0;
    if (String_EqualNoCaseCC(time_name, sizeof time_name, name, name_count)) {
        result_t result = TimeAndDate_Time(text, sizeof text, &text_length);

        end_clock_text(result, text, text_length);
    } else if (String_EqualNoCaseCC(date_name, sizeof date_name, name, name_count)) {
        result_t result = TimeAndDate_Date(text, sizeof text, &text_length);

        end_clock_text(result, text, text_length);
    } else if (String_EqualNoCaseCC(version_name, sizeof version_name, name, name_count)) {
        String_CopySC(panos_version, text, sizeof text);
    } else {
        return false;
    }
    text_length = String_LengthC(text, sizeof text);
    if (text_length <= count) {
        String_CopyCC(text, sizeof text, value, count);
        *length = text_length;
    }
    return true;
}

/* Gets one of Panos's own names. They come after those in the store. Acorn: 0AD5D */
static result_t get_special_name(uint32_t index, char *name, uint32_t count, uint32_t *length)
{
    static const char *const names[] = {time_name, date_name, version_name};

    if (index >= sizeof names / sizeof *names) {
        return own_error(GLOBAL_NOT_FOUND);
    }
    if (String_LengthS(names[index]) > count) {
        return BUFFER_TOO_SMALL;
    }
    String_CopySC(names[index], name, count);
    *length = String_LengthS(names[index]);
    return 0;
}

/* ---- For programs ---- */

/* Allocates the store, and sets the only string that is there from the start. The name is ours.
   Acorn: 0A758 */
void GlobalString_Initialise(uint32_t size)
{
    static const char module[] = "GlobalString";
    static const char no_store[] = "store allocation failed";
    static const char not_set[] = "unexpected error";

    if (!GlobalString_AllocateStore(size)) {
        Debug_InitialisationFails(module, sizeof module - 1, no_store, sizeof no_store - 1);
    }
    if (GlobalString_SetGlobalString("File$-", 6, "-", 2) < 0) {
        Debug_InitialisationFails(module, sizeof module - 1, not_set, sizeof not_set - 1);
    }
}

/* Gets the value of a name. Acorn: 0AC4A */
result_t GlobalString_GetGlobalString(char *value, uint32_t value_count, uint32_t *length,
                                      const char *name, uint32_t name_count)
{
    uint32_t at;

    if (is_reserved(name, name_count) &&
        get_special(name, name_count, value, value_count, length)) {
        return *length == 0 ? BUFFER_TOO_SMALL : 0;
    }
    if (!GlobalString_Find(name, name_count, &at)) {
        return name_error(GLOBAL_NOT_FOUND, name, name_count);
    }
    if (!GlobalString_CopyItem(GlobalString_AfterItem(at), value, value_count)) {
        return BUFFER_TOO_SMALL;
    }
    *length = String_LengthC(value, value_count);
    return 0;
}

/* Gives a name a value, in place of any that it had.
   FAULT: the old value is removed first. So if there isn't room for the new one, or if it has more
   than 255 characters, both are lost. Acorn: 0ACD1 */
result_t GlobalString_SetGlobalString(const char *name, uint32_t name_count, const char *value,
                                      uint32_t value_count)
{
    uint32_t at;

    if (is_reserved(name, name_count)) {
        return name_error(GLOBAL_CANT_SET, name, name_count);
    }
    if (GlobalString_Find(name, name_count, &at)) {
        GlobalString_Remove(at);
    }
    if (!GlobalString_Add(name, name_count, value, value_count)) {
        return own_error(GLOBAL_FULL);
    }
    return 0;
}

/* Removes a name. Acorn: 0AD1D */
result_t GlobalString_DeleteGlobalString(const char *name, uint32_t count)
{
    uint32_t at;

    if (is_reserved(name, count)) {
        return name_error(GLOBAL_CANT_DELETE, name, count);
    }
    if (!GlobalString_Find(name, count, &at)) {
        return name_error(GLOBAL_NOT_FOUND, name, count);
    }
    GlobalString_Remove(at);
    return 0;
}

/* Gets a name by its number, which starts at 0. Setting or deleting any string can change the
   numbers. Fails if there are no more. Acorn: 0ADCF */
result_t GlobalString_GetGlobalStringName(char *name, uint32_t count, uint32_t *length,
                                          uint32_t index)
{
    uint32_t at = 0;

    while (index != 0 && GlobalString_IsItem(at)) {
        at = GlobalString_AfterItem(GlobalString_AfterItem(at));
        index--;
    }
    if (!GlobalString_IsItem(at)) {
        return get_special_name(index, name, count, length);
    }
    if (!GlobalString_CopyItem(at, name, count) || !GlobalString_Lengthen(name, count)) {
        return BUFFER_TOO_SMALL;
    }
    *length = String_LengthC(name, count);
    return 0;
}

/* ---- The same, but an error is signalled and not returned ---- */

/* Returns the length of the value. Acorn: 0AE44 */
uint32_t GlobalString_XGetGlobalString(char *value, uint32_t value_count, const char *name,
                                       uint32_t name_count)
{
    uint32_t length = 0;
    result_t result = GlobalString_GetGlobalString(value, value_count, &length, name, name_count);

    if (result < 0) {
        Handler_SystemSignal(result, X_ARGUMENTS);
    }
    return length;
}

/* Acorn: 0AE6B */
void GlobalString_XDeleteGlobalString(const char *name, uint32_t count)
{
    result_t result = GlobalString_DeleteGlobalString(name, count);

    if (result < 0) {
        Handler_SystemSignal(result, X_DELETE_ARGUMENTS);
    }
}

/* Acorn: 0AE86 */
void GlobalString_XSetGlobalString(const char *name, uint32_t name_count, const char *value,
                                   uint32_t value_count)
{
    result_t result = GlobalString_SetGlobalString(name, name_count, value, value_count);

    if (result < 0) {
        Handler_SystemSignal(result, X_ARGUMENTS);
    }
}

/* Acorn: 0AEA7 */
void GlobalString_XGetGlobalStringName(char *name, uint32_t count, uint32_t *length, uint32_t index)
{
    result_t result = GlobalString_GetGlobalStringName(name, count, length, index);

    if (result < 0) {
        Handler_SystemSignal(result, X_ARGUMENTS);
    }
}
