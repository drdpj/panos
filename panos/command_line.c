/* Command: lines. From Panos 1.40, module 39 (117A4 to 11968, and 11DA8). */
#include "command_private.h"
#include "io.h"
#include "utils.h"

enum {
    LINE_FEED = 10,
};

/* ---- Reading ---- */

/* Reads characters up to a line feed. A '~' just before it joins the next line to this one. A
   character that doesn't fit is lost. Returns an error at the end of the file. */
static result_t read_characters(char *line, uint32_t count)
{
    uint32_t length = 0;
    result_t c = IO_ReadByte();

    while (c >= 0 && c != LINE_FEED) {
        if (c == '~' && IO_CurrentByte() == LINE_FEED) {
            (void)IO_ReadByte();
        } else if (length < count) {
            line[length] = (char)c;
            length++;
        }
        c = IO_ReadByte();
    }
    if (length < count) {
        line[length] = 0;
    }
    return c;
}

/* Reads a line from the input. The end of a command file isn't an error, but there are no more
   lines to obey. When the user is typing, it is, or it may be Escape. Then nothing more can be read
   from that stream, so another is opened. Acorn: 117A4 */
result_t Command_ReadLine(char *line, uint32_t count)
{
    result_t result = read_characters(line, count);

    if (result >= 0) {
        return result;
    }
    if (!command_state.interactive) {
        command_state.finished = true;
        return 0;
    }
    IO_XCloseStream(IO_XInputStream());
    IO_XSelectInput(IO_XFindInput("kb:", 3));
    return result;
}

/* ---- Taking apart ---- */

/* Acorn: 00BA0, in module 6 */
static char capital(char c)
{
    return c >= 'a' && c <= 'z' ? (char)(c - 'a' + 'A') : c;
}

static bool is_blank(char c)
{
    return c == ' ' || c == '\t';
}

/* Returns where the word that a line begins with ends, or 0 if it isn't this word. There can be a
   '$' in front, and spaces. */
static uint32_t find_word(const char *word, const char *line, uint32_t count)
{
    uint32_t i = line[0] == '$' ? 1 : 0;

    while (i < count && is_blank(line[i])) {
        i++;
    }
    for (; *word; word++) {
        if (i >= count || capital(line[i]) != capital(*word)) {
            return 0;
        }
        i++;
    }
    return i >= count || line[i] == 0 || is_blank(line[i]) ? i : 0;
}

/* If a line begins with this word, such as ".key", takes it off the line, perhaps with the spaces
   after it, and returns true. If not, the line stays as it was. Acorn: 11889 */
bool Command_TakeWord(const char *word, bool take_spaces, char *line, uint32_t count)
{
    uint32_t length = 0;
    uint32_t i = find_word(word, line, count);

    if (i == 0) {
        return false;
    }
    while (take_spaces && i < count && is_blank(line[i])) {
        i++;
    }
    for (; i < count && line[i] != 0; i++) {
        line[length] = line[i];
        length++;
    }
    line[length] = 0;
    return true;
}

/* Divides a line into the name of a command and its arguments. Returns false if there is nothing in
   it. Acorn: 11DA8 */
bool Command_Divide(const char *line, uint32_t count, char *name, uint32_t name_count,
                    char *arguments, uint32_t arguments_count)
{
    uint32_t i = 0;

    if (!Utils_ExtractElement(line, count, &i, name, name_count)) {
        return false;
    }
    uint32_t length = String_LengthC(line, count);
    while (i < length && is_blank(line[i])) {
        i++;
    }
    String_ExtractCC(line, count, i, length, arguments, arguments_count);
    return true;
}
