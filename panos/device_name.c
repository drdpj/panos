/* Device: taking names such as "adfs:report" apart. From Panos 1.40, module 23 (06FCC to 073AE).

   A name can be an alias. If the global string "Context$fred" is "adfs:$.fred.", then the name
   "fred:report" means "adfs:$.fred.report". */
#include "device.h"
#include "file.h"

enum {
    /* A count of 255, for an array of 256. The original leaves the last one out too. */
    ALIAS_COUNT = 255,
    ALIAS_NAME_COUNT = 37,
    MOST_ALIASES = 10, /* one after another. More must be a circle */
    FILE_BAD_DEVICE = 8,
};

/* The device for a name that doesn't say. */
static address_t default_device = NIL;

/* The name is ours. Acorn: part of 07414 */
void Device_SetDefault(address_t device)
{
    default_device = device;
}

/* ---- Aliases ---- */

/* Looks for the alias of a device. If there is one, puts what it stands for in "value", sets
 *length and returns true. */
static bool find_alias(const struct parts *parts, char *value, uint32_t *length)
{
    static const char prefix[] = "Context$";
    char alias_name[ALIAS_NAME_COUNT];

    if (String_LengthC(parts->name, parts->name_count) > DEVICE_PART_COUNT) {
        return false;
    }
    String_ConcatCC(prefix, sizeof prefix - 1, parts->name, parts->name_count, alias_name,
                    sizeof alias_name);
    return GlobalString_GetGlobalString(value, ALIAS_COUNT, length, alias_name,
                                        sizeof alias_name) >= 0;
}

/* Puts an alias's value in place of the device, and before the data. Sets *has_device if the value
   has a device too, which may be another alias. Returns false if it doesn't fit. */
static bool apply_alias(struct parts *parts, char *value, uint32_t length, bool *has_device)
{
    uint32_t colon = 1;

    *has_device = String_FindC(value, ALIAS_COUNT, ':', &colon);
    if (*has_device) {
        if (colon > parts->name_count) {
            return false;
        }
        String_ExtractCC(value, ALIAS_COUNT, 0, colon, parts->name, parts->name_count);
        String_ExtractCC(value, ALIAS_COUNT, colon + 1, length, value, ALIAS_COUNT);
    } else {
        parts->name[0] = 0;
    }
    if (String_LengthC(value, ALIAS_COUNT) + String_LengthC(parts->data, parts->data_count) >
        parts->data_count) {
        return false;
    }
    String_ConcatCC(value, ALIAS_COUNT, parts->data, parts->data_count, parts->data,
                    parts->data_count);
    return true;
}

/* Replaces aliases until the device isn't one. "s" is the whole name, for the message of an
   error. Acorn: 06FCC */
static result_t replace_aliases(const char *s, uint32_t count, struct parts *parts)
{
    char value[ALIAS_COUNT + 1];
    uint32_t length;
    bool has_device = true;

    for (int aliases = 1; has_device && find_alias(parts, value, &length); aliases++) {
        if (aliases > MOST_ALIASES || !apply_alias(parts, value, length, &has_device)) {
            return Device_ErrorWithText(IO_BAD_ALIAS, s, count);
        }
    }
    return 0;
}

/* ---- The parts of a name ---- */

/* Divides a name at the first colon, but not one that it begins with. Without a colon it is all
   data. Then replaces aliases. */
static result_t divide(const char *s, uint32_t count, struct parts *parts)
{
    uint32_t length = String_LengthC(s, count);
    uint32_t colon = 1;

    if (!String_FindC(s, count, ':', &colon)) {
        if (length > parts->data_count) {
            return Device_ErrorWithText(IO_BAD_DATA, s, count);
        }
        String_CopyCC(s, count, parts->data, parts->data_count);
        parts->name[0] = 0;
        return 0;
    }
    if (colon > parts->name_count) {
        return Device_ErrorWithText(IO_BAD_DEVICE, s, count);
    }
    String_ExtractCC(s, count, 0, colon, parts->name, parts->name_count);
    if (length - colon > parts->data_count) {
        return Device_ErrorWithText(IO_BAD_DATA, s, count);
    }
    String_ExtractCC(s, count, colon + 1, length, parts->data, parts->data_count);
    return replace_aliases(s, count, parts);
}

/* Takes a dot off the end, as in "$.fred.", but leaves one that is part of "..". Two dots alone
   lose one. */
static void remove_last_dot(struct parts *parts)
{
    char *data = parts->data;
    uint32_t length = String_LengthC(data, parts->data_count);

    if (length == 0 || data[length - 1] != '.') {
        return;
    }
    if (length < 3 || data[length - 2] != '.') {
        data[length - 1] = 0;
    }
}

/* Is this the name of one of the four streams that IO remembers? If so, sets *result to the
   stream, or to the error if there is none. */
static bool is_special(const struct parts *parts, result_t *result)
{
    static const struct {
        const char *name;
        result_t (*stream)(void);
    } special_names[] = {
        {"INPUT", IO_InputStream},
        {"OUTPUT", IO_OutputStream},
        {"CONTROL", IO_ControlStream},
        {"ERROR", IO_ErrorStream},
    };

    for (unsigned i = 0; i < sizeof special_names / sizeof *special_names; i++) {
        const char *name = special_names[i].name;

        if (String_EqualNoCaseCC(name, String_LengthS(name), parts->name, parts->name_count)) {
            *result = special_names[i].stream();
            return true;
        }
    }
    return false;
}

/* Finds the device by its name, up to any '#'. If there is no name, uses the default. The part from
   the '#' is kept in the name. */
static result_t find_device(struct parts *parts, bool allow_special)
{
    char name[DEVICE_NAME_SIZE];
    uint32_t hash = 0;
    address_t before;

    String_FindC(parts->name, parts->name_count, '#', &hash);
    if (hash > DEVICE_NAME_SIZE) {
        return Device_ErrorWithText(IO_BAD_DEVICE, parts->name, parts->name_count);
    }
    String_ExtractCC(parts->name, parts->name_count, 0, hash, name, sizeof name);
    String_ExtractCC(parts->name, parts->name_count, hash,
                     String_LengthC(parts->name, parts->name_count), parts->name,
                     parts->name_count);

    bool found = IO_FindDevice(name, sizeof name, &before, &parts->device);
    const char *full_name = name;
    if (found && hash == 0) {
        parts->device = default_device;
        if (default_device == NIL) {
            return Device_ErrorWithText(IO_BAD_DEVICE, parts->name, parts->name_count);
        }
        full_name = ((const struct device *)AT(default_device))->name;
    }
    String_ConcatCC(full_name, DEVICE_NAME_SIZE, parts->name, parts->name_count, parts->name,
                    parts->name_count);
    if (found) {
        if (!allow_special) {
            parts->flag = hash != 0;
        }
        return 0;
    }
    if (allow_special) {
        return Device_ErrorWithText(IO_BAD_DEVICE, parts->name, parts->name_count);
    }
    return Error_WithText(FACILITY_FILE, FILE_BAD_DEVICE, parts->name, parts->name_count);
}

/* Takes a name apart, and finds its device. If special names are allowed and it is one, returns
   the stream and sets the flag. "check_data" checks that the data could be the name of a file, and
   "logical" says that it isn't as the disc has it. The name is ours. Acorn: 07114 */
result_t Device_Split(const char *s, uint32_t count, struct parts *parts, bool allow_special,
                      bool check_data, bool logical)
{
    result_t result = divide(s, count, parts);

    if (result < 0) {
        return result;
    }
    remove_last_dot(parts);
    if (allow_special && parts->name[0] != 0 && is_special(parts, &result)) {
        parts->flag = 1;
        return result;
    }
    parts->flag = 0;
    if (check_data) {
        result = File_CheckName(parts->data, parts->data_count, logical);
        if (result < 0) {
            return result;
        }
    }
    return find_device(parts, allow_special);
}
