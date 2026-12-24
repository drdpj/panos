/* DecodeArg: reading characters and words. From Panos 1.40, module 35 (0E91E to 0EC8B).

   A '\' before a character makes it an ordinary one. A word can be in quotes, of either kind. */
#include "decode_private.h"

struct scanner scanner;

/* ---- Errors ---- */

/* An error in a key string, which is the program's fault. Acorn: 0E644 */
result_t Decode_KeyError(uint32_t code, const char *text, uint32_t count)
{
    return Error_WithText(FACILITY_KEY_STRING, code, text, count);
}

/* An error in what the user typed. Acorn: 0E65A */
result_t Decode_UserError(uint32_t code, const char *text, uint32_t count)
{
    return Error_WithText(FACILITY_PARAMETER, code, text, count);
}

/* Acorn: 0E91E */
bool Decode_Ok(void)
{
    return scanner.error == 0;
}

/* Remembers an error, unless there was one already. Acorn: 0E930, 0E99B */
void Decode_SetError(uint32_t code)
{
    if (Decode_Ok()) {
        scanner.error = Error_WithText(scanner.facility, code, "", 1);
    }
}

/* The same, for a message that has a word in it.
   DIFFERENT: with no word, the original's message has whatever is at address 0. Acorn: 0E964 */
void Decode_SetErrorWithString(uint32_t code, address_t string)
{
    const char *text = Decode_Text(string);

    if (Decode_Ok()) {
        scanner.error =
            Error_WithText(scanner.facility, code, text, text[0] ? String_LengthS(text) : 1);
    }
}

/* ---- Characters ---- */

/* Starts to read a text. Acorn: 0E9EC */
void Decode_Select(const char *text, uint32_t count)
{
    scanner.text = text;
    scanner.length = String_LengthC(text, count);
    scanner.offset = 0;
}

/* Gets the next character without taking it. At the end sets it to zero and returns false.
   Acorn: 0EA56 */
bool Decode_Peek(char *c)
{
    bool more = scanner.offset < scanner.length;

    *c = more ? scanner.text[scanner.offset] : 0;
    return more;
}

/* Takes the next character. Acorn: 0EA2D */
bool Decode_Next(char *c)
{
    scanner.last_offset = scanner.offset;
    if (!Decode_Peek(c)) {
        return false;
    }
    scanner.offset++;
    return true;
}

/* Puts back the character that was taken last. Acorn: 0EA78 */
void Decode_Back(void)
{
    scanner.offset = scanner.last_offset - (scanner.escaped ? 1 : 0);
    scanner.escaped = false;
}

/* Takes the next character, and a '\' in front of it. Acorn: 0EAB7 */
bool Decode_NextEscaped(char *c)
{
    scanner.escaped = false;
    if (!Decode_Next(c)) {
        return false;
    }
    if (*c != '\\') {
        return true;
    }
    if (!Decode_Next(c)) {
        Decode_SetError(DECODE_NOTHING_ESCAPED);
        return false;
    }
    scanner.escaped = true;
    return true;
}

/* The original has a set of characters, which is made when it starts. Acorn: 10617 */
bool Decode_IsSpace(char c)
{
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f';
}

/* Acorn: 0EAF3 */
void Decode_SkipSpace(void)
{
    char c;

    while (Decode_Next(&c) && Decode_IsSpace(c)) {
    }
    Decode_Back();
}

/* Takes a '-' if it begins a name. If it doesn't, as in "-3", takes nothing and returns false. */
bool Decode_NextIsName(void)
{
    char c;

    if (Decode_Next(&c) && c == '-' && Decode_Peek(&c) && (c < '0' || c > '9')) {
        return true;
    }
    Decode_Back();
    return false;
}

/* ---- Words ---- */

/* Is this one of the characters that end a word? A ' ' stands for any space. Acorn: 0EB18 */
static bool is_ending(const char *endings, char c)
{
    uint32_t index = 0;

    return String_FindC(endings, ANY_COUNT, Decode_IsSpace(c) ? ' ' : c, &index);
}

/* Takes what is in front of a word. If that changes what ends the word, puts it in "ending" and
   returns true. */
static bool take_opening(bool brackets, char *ending)
{
    char c;

    scanner.quoted = false;
    if (!Decode_Next(&c)) {
        return false;
    }
    if (c == '"' || c == '\'') {
        *ending = c;
        scanner.quoted = true;
        return true;
    }
    if (c == '<' && brackets) {
        *ending = '>';
        Decode_SkipSpace();
        return true;
    }
    Decode_Back();
    return false;
}

/* Reads characters up to one that ends the word, and returns how many. A character that doesn't fit
   is an error. */
static uint32_t read_characters(char *buffer, const char *endings)
{
    uint32_t length = 0;
    char c;

    while (Decode_NextEscaped(&c) && (scanner.escaped || !is_ending(endings, c))) {
        if (length < DECODE_BUFFER_SIZE) {
            buffer[length] = c;
            length++;
        } else {
            Decode_SetError(DECODE_LONG_WORD);
        }
    }
    Decode_Back();
    return length;
}

/* Reads a word, and makes a string of it. Any of "endings" ends it, but isn't taken. If "brackets"
   is true it can also be in "<>", and then the '>' isn't taken either. The end of quotes is. A word
   can be empty only if it was in quotes. Returns false, with NIL, if there is no word, or after an
   error. Acorn: 0EB7F */
bool Decode_ReadWord(bool brackets, const char *endings, address_t *word)
{
    char buffer[DECODE_BUFFER_SIZE];
    char ending[2] = "";
    char c;

    if (take_opening(brackets, ending)) {
        endings = ending;
    }
    uint32_t length = read_characters(buffer, endings);
    if (scanner.quoted && !(Decode_Next(&c) && is_ending(endings, c))) {
        Decode_SetError(DECODE_NO_QUOTE);
    }
    *word = NIL;
    if (Decode_Ok() && (scanner.quoted || length > 0)) {
        if (length < sizeof buffer) {
            buffer[length] = 0;
        }
        *word = Decode_Keep(String_CopyCS(buffer, sizeof buffer));
    }
    return Decode_Ok() && *word != NIL;
}
