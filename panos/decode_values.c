/* DecodeArg: the values of a keyword. From Panos 1.40, module 35 (0EEEC to 0F255). */
#include "decode_private.h"

enum {
    MORE_VALUES = 4, /* how many more there is room for, each time the array grows */
};

/* ---- The array ---- */

/* Copies what an array had into a new one, and gives back the old one. */
static void replace_values(struct keyword *keyword, address_t new)
{
    const struct value *from = AT(keyword->values);
    struct value *to = AT(new);

    for (uint32_t i = 0; i < keyword->size; i++) {
        to[i] = from[i];
    }
    Decode_Dispose(&keyword->values);
    keyword->values = new;
}

static void replace_files(struct keyword *keyword, address_t new)
{
    const struct directory_information *from = AT(keyword->files);
    struct directory_information *to = AT(new);

    for (uint32_t i = 0; i < keyword->size; i++) {
        to[i] = from[i];
    }
    Decode_Dispose(&keyword->files);
    keyword->files = new;
}

/* Makes room for more values. FAULT: if there is room for only one of the two arrays, that one is
   lost. Acorn: 0F14B */
static void grow(struct keyword *keyword)
{
    uint32_t size = keyword->size == 0 ? 1 : keyword->size + MORE_VALUES;
    bool has_files = keyword->type == ARGUMENT_FILE;
    address_t values;
    address_t files = NIL;

    Decode_New(&values, size * sizeof(struct value));
    if (Decode_Ok() && has_files) {
        Decode_New(&files, size * sizeof(struct directory_information));
    }
    if (!Decode_Ok()) {
        return;
    }
    for (uint32_t i = 0; i < size; i++) {
        ((struct value *)AT(values))[i].content = NIL;
    }
    replace_values(keyword, values);
    if (has_files) {
        replace_files(keyword, files);
    }
    keyword->size = size;
}

/* Puts a value in the next place.
   FAULT: if a default was there, its string isn't given back. Acorn: 0F0C4 */
static void add_value(struct keyword *keyword, const struct value *value,
                      const struct directory_information *information)
{
    uint32_t index = keyword->next_index;

    if (keyword->quantity <= index) {
        keyword->quantity = index + 1;
    }
    if (keyword->quantity > keyword->most_quantity) {
        Decode_SetErrorWithString(DECODE_TOO_MANY_VALUES, keyword->names);
        return;
    }
    if (keyword->size <= index) {
        grow(keyword);
    }
    if (!Decode_Ok()) {
        return;
    }
    ((struct value *)AT(keyword->values))[index] = *value;
    if (keyword->type == ARGUMENT_FILE) {
        ((struct directory_information *)AT(keyword->files))[index] = *information;
    }
    keyword->next_index++;
}

/* Gives back all the values. For one that was wrong, the content is a string, whatever its type.
   Acorn: 0F200 */
void Decode_RemoveValues(struct keyword *keyword)
{
    bool has_text = (TEXT_TYPES >> keyword->type & 1) != 0;
    struct value *values = AT(keyword->values);

    for (uint32_t i = 0; i < keyword->size; i++) {
        if (has_text || values[i].error < 0) {
            Decode_DisposeString(&values[i].content);
        }
    }
    Decode_Dispose(&keyword->values);
    if (keyword->type == ARGUMENT_FILE) {
        Decode_Dispose(&keyword->files);
    }
    keyword->size = 0;
}

/* ---- Files ---- */

/* Adds one of the files that a pattern matches. Acorn: 0F081 */
static result_t add_file(const char *name, uint32_t count,
                         const struct directory_information *information, uintptr_t argument)
{
    struct value value = {.content = Decode_Keep(String_CopyCS(name, count))};

    add_value((struct keyword *)argument, &value, information);
    return scanner.error;
}

/* Takes a string that names a file, and puts the whole name in a buffer: with the keyword's
   extension if it had none. */
static void take_name(const struct keyword *keyword, address_t *string, char *name)
{
    uint32_t index = 0;
    address_t whole = *string;

    if (keyword->extension != NIL && !String_FindS(Decode_Text(*string), '-', &index)) {
        whole = Decode_Keep(String_ConcatSS(Decode_Text(*string), Decode_Text(keyword->extension)));
        Decode_DisposeString(string);
    }
    *string = NIL;
    String_CopySC(Decode_Text(whole), name, DECODE_BUFFER_SIZE);
    Decode_DisposeString(&whole);
}

/* Adds each file that a name or pattern matches. If there is none, makes "value" say so and returns
   false. */
static bool add_files(struct keyword *keyword, address_t *string, struct value *value)
{
    char name[DECODE_BUFFER_SIZE];

    take_name(keyword, string, name);
    result_t found = File_ExpandWithInfo(name, sizeof name, add_file, (uintptr_t)keyword, false);
    if (found > 0) {
        return true;
    }
    if (found == 0) {
        uint32_t code = File_IsWild(name, sizeof name) ? DECODE_NO_FILES : DECODE_NO_FILE;
        found = Decode_UserError(code, name, sizeof name);
    }
    value->error = found;
    value->content = Decode_Keep(String_CopyCS(name, sizeof name));
    return false;
}

/* ---- Making a value ---- */

/* Makes a value from a string, and takes the string if it becomes the value. Returns true if there
   is nothing more to add. */
static bool convert(struct keyword *keyword, address_t *string, struct value *value)
{
    const char *text = Decode_Text(*string);

    switch (keyword->type) {
    case ARGUMENT_INTEGER:
        value->error = Convert_StringToInteger((int32_t *)&value->content, text, ANY_COUNT);
        return false;
    case ARGUMENT_CARDINAL:
        value->error = Convert_StringToCardinal(&value->content, text, ANY_COUNT);
        return false;
    case ARGUMENT_BOOLEAN:
        value->error = Convert_StringToBoolean(&value->content, text, ANY_COUNT);
        return false;
    case ARGUMENT_FILE:
        return add_files(keyword, string, value);
    case ARGUMENT_STATE:
        return false;
    default:
        value->content = *string;
        *string = NIL;
        return false;
    }
}

/* Makes the content of a wrong value the information of its error, as errors keep that for only a
   short time. */
static void keep_information(const struct keyword *keyword, struct value *value)
{
    char text[DECODE_BUFFER_SIZE];
    uint32_t length;

    (void)Error_GetErrorInformation(text, sizeof text, &length, value->error);
    if ((TEXT_TYPES >> keyword->type & 1) != 0) {
        Decode_DisposeString(&value->content);
    }
    value->content = Decode_Keep(String_CopyCS(text, sizeof text));
}

/* Adds to a keyword the value that a string says. One that is wrong is added too, with its error.
   The program finds out about that when it asks for the value. The string is given back.
   DIFFERENT: for a file that isn't there, the original keeps information that was never set.
   Acorn: 0EEEC */
void Decode_AddFromString(struct keyword *keyword, address_t *string)
{
    static const struct directory_information nothing;
    struct value value = {0};

    if (convert(keyword, string, &value)) {
        return;
    }
    Decode_DisposeString(string);
    if (!Decode_Ok()) {
        return;
    }
    if (value.error < 0) {
        keep_information(keyword, &value);
    }
    add_value(keyword, &value, &nothing);
}
