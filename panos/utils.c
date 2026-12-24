/* Utils: small jobs on lines of text. From Panos 1.40, module 26 (0AED4 to 0B1B2). Its other
   procedures are in string_compare.c and global_string_store.c. The names of the last two are ours.
 */
#include "utils.h"

enum {
    LONGEST_EXTENSION = 4, /* without its '-' */
};

/* Is this between two elements? */
static bool is_separator(char c)
{
    return c == ' ' || c == '\t' || c == ',';
}

/* Gets the next element of a line, starting at *index, and sets *index to where it ends. There are
   spaces, tabs or commas between them. If one is too long, gets only its start. Returns false at
   the end. Acorn: 0AED4 */
bool Utils_ExtractElement(const char *text, uint32_t count, uint32_t *index, char *element,
                          uint32_t element_count)
{
    uint32_t length = 0;
    uint32_t i = *index;

    while (i < count && is_separator(text[i])) {
        i++;
    }
    bool found = i < count && text[i] != 0;
    while (found && i < count && text[i] != 0 && !is_separator(text[i])) {
        if (length < element_count) {
            element[length] = text[i];
            length++;
        }
        i++;
    }
    if (found && length < element_count) {
        element[length] = 0;
    }
    *index = i;
    return found;
}

/* Does the name of a file end with an extension, such as "-cmd"? The name in front of that needs at
   least one character. A '-' alone at the end counts too. Acorn: 0B0BE */
bool Utils_HasExtension(const char *name, uint32_t count)
{
    uint32_t length = String_LengthC(name, count);

    for (uint32_t i = 1; i < length && i <= LONGEST_EXTENSION + 1; i++) {
        char c = name[length - i];

        if (c == '-') {
            return true;
        }
        if (c == '.' || c == ':') {
            return false;
        }
    }
    return false;
}

/* Copies the name of a file, and adds an extension if it has none. The original can also be given
   one without its '-', but never is. Acorn: 0B137 */
void Utils_AddExtension(const char *name, uint32_t count, const char *extension, char *to,
                        uint32_t to_count)
{
    if (Utils_HasExtension(name, count)) {
        String_CopyCC(name, count, to, to_count);
    } else {
        String_ConcatCC(name, count, extension, String_LengthS(extension), to, to_count);
    }
}
