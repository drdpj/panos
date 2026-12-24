/* DecodeArg: finding a keyword by its name. From Panos 1.40, module 35 (0E670 to 0E828). */
#include "decode_private.h"

/* How a word matches the names of a keyword. */
enum match {
    MATCH_WHOLE = 0,
    MATCH_SHORT = 1, /* it leaves out the end of a name, which begins with a small letter */
    MATCH_NONE = 2,
};

/* Acorn: 00BA0, in module 6 */
static char capital(char c)
{
    return c >= 'a' && c <= 'z' ? (char)(c - 'a' + 'A') : c;
}

/* Compares a word with one name, which ends before "end". Only the first letter that is left out
   has to be a small one. */
static enum match match_name(const char *name, const char *end, const char *word)
{
    while (name < end && *word) {
        if (capital(*name) != capital(*word)) {
            return MATCH_NONE;
        }
        name++;
        word++;
    }
    if (name == end) {
        return *word ? MATCH_NONE : MATCH_WHOLE;
    }
    return (uint8_t)*name >= 'a' ? MATCH_SHORT : MATCH_NONE;
}

/* Compares a word with each of a keyword's names. There is a '=' between them. Acorn: 0E694 */
static enum match match_names(const char *names, const char *word)
{
    uint32_t length = String_LengthS(names);

    for (uint32_t end = 0; end < length; end++) {
        const char *name = names + end;

        (void)String_FindS(names, '=', &end);
        enum match match = match_name(name, names + end, word);
        if (match != MATCH_NONE) {
            return match;
        }
    }
    return MATCH_NONE;
}

/* Finds the keyword that a word names. If there is none, returns false with an error, and leaves
   *keyword as it was.
   FAULT: a word that is short for two names is an error even if it is the whole of a later one.
   Acorn: 0E729 */
bool Decode_FindKeyword(const char *word, address_t keywords, address_t *keyword, result_t *error)
{
    address_t found = NIL;

    for (address_t i = keywords; i != NIL; i = Decode_Keyword(i)->next) {
        enum match match = match_names(Decode_Text(Decode_Keyword(i)->names), word);

        if (match == MATCH_WHOLE) {
            *keyword = i;
            return true;
        }
        if (match == MATCH_SHORT && found != NIL) {
            *error = Decode_UserError(DECODE_AMBIGUOUS, word, ANY_COUNT);
            return false;
        }
        if (match == MATCH_SHORT) {
            found = i;
        }
    }
    if (found == NIL) {
        *error = Decode_UserError(DECODE_UNKNOWN_KEYWORD, word, ANY_COUNT);
        return false;
    }
    *keyword = found;
    return true;
}

/* Is this from DecodeInit, and not given back? Acorn: 0E670 */
bool Decode_IsValid(address_t arguments)
{
    const struct decoded *decoded = AT(arguments);

    return arguments != NIL && String_EqualCC(decoded->password, 5, "Keith", 5);
}

/* Finds the argument that a program asks for. It must have one of these types.
   DIFFERENT: the original doesn't end a name of 41 characters, so it goes on with whatever is on
   the stack. A longer one stops the program. Acorn: 0E7B6 */
result_t Decode_FindArgument(address_t arguments, const char *name, uint32_t count, uint32_t types,
                             address_t *keyword)
{
    char word[DECODE_NAME_COUNT + 1];
    result_t error = 0;

    if (!Decode_IsValid(arguments)) {
        return Decode_KeyError(DECODE_BAD_INFORMATION, "", 1);
    }
    String_CopyCC(name, count, word, DECODE_NAME_COUNT);
    word[DECODE_NAME_COUNT] = 0;
    const struct decoded *decoded = AT(arguments);
    if (!Decode_FindKeyword(word, decoded->keywords, keyword, &error)) {
        return error;
    }
    if ((types >> Decode_Keyword(*keyword)->type & 1) == 0) {
        return Decode_KeyError(DECODE_WRONG_TYPE, "", 1);
    }
    return 0;
}
