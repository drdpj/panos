/* DecodeArg: reading what the user typed. From Panos 1.40, module 35 (0F40E to 0F8AC). */
#include "decode_private.h"

/* How far the text has been read. */
struct parser {
    address_t keywords; /* all of them */
    address_t keyword;  /* the one that the next value is for */
    address_t next;     /* the next one that needs no name */
    address_t word;     /* the last word, or NIL */
    uint32_t start;     /* where the text of a literal begins */
};

/* ---- Names ---- */

/* Finds the keyword that a word names, which can have "no" in front. If "mark" is true, the keyword
   is marked as given.
   FAULT: every keyword can have "no", and not only those with option N. Acorn: 0F40E */
static bool find(const struct parser *parser, const char *word, bool mark, address_t *keyword,
                 result_t *error)
{
    result_t second_error;
    bool state = true;

    if (!Decode_FindKeyword(word, parser->keywords, keyword, error)) {
        if ((word[0] != 'N' && word[0] != 'n') || (word[1] != 'O' && word[1] != 'o') ||
            !Decode_FindKeyword(word + 2, parser->keywords, keyword, &second_error)) {
            return false;
        }
        state = false;
    }
    if (mark) {
        Decode_Keyword(*keyword)->present = true;
        Decode_Keyword(*keyword)->state = state;
    }
    return true;
}

/* Skips the keywords that need a name. Acorn: 0F6AB */
static void skip_named(address_t *keyword)
{
    while (*keyword != NIL && Decode_Keyword(*keyword)->only_by_name != 0) {
        *keyword = Decode_Keyword(*keyword)->next;
    }
}

/* ---- Values that aren't one word ---- */

static bool takes_text(address_t keyword)
{
    return keyword != NIL && (Decode_Keyword(keyword)->type == ARGUMENT_REST ||
                              Decode_Keyword(keyword)->type == ARGUMENT_LITERAL);
}

/* What read_items finds. */
struct items {
    uint32_t end;   /* where they end */
    uint32_t count; /* how many there are. One in quotes is one, and so is any other character */
    bool quoted;    /* is one of them in quotes? */
};

/* Reads up to the next name of a keyword, or the end.
   FAULT: a '-' inside a word counts too. If there is a keyword "list", then "a-list" ends at the
   'a'. */
static struct items read_items(const struct parser *parser)
{
    struct items items = {0};
    address_t word = NIL;
    char c;

    for (;;) {
        Decode_DisposeString(&word);
        items.end = scanner.offset;
        Decode_SkipSpace();
        if (!Decode_Next(&c)) {
            return items;
        }
        if (c == '-' && Decode_ReadWord(false, " ", &word)) {
            address_t keyword = NIL;
            result_t error;

            if (find(parser, Decode_Text(word), false, &keyword, &error)) {
                scanner.offset = items.end;
                Decode_DisposeString(&word);
                return items;
            }
        } else if (c == '\'' || c == '"') {
            Decode_Back();
            if (Decode_ReadWord(false, " ", &word)) {
                items.quoted = scanner.quoted;
            }
        }
        items.count++;
    }
}

/* Makes the word all the text up to the next name, without the quotes if all of it is in quotes. */
static void take_literal(struct parser *parser)
{
    scanner.offset = parser->start;
    Decode_SkipSpace();
    parser->start = scanner.offset;
    struct items items = read_items(parser);
    if (items.quoted && items.count == 1) {
        parser->start++;
        items.end--;
    }
    parser->word = Decode_Keep(String_ExtractSS(scanner.text, parser->start, items.end));
}

/* Makes the word all the text for a keyword with option L or R.
   FAULT: the word that was there isn't given back. Acorn: 0F499 */
static void take_text(struct parser *parser, uint32_t type)
{
    if (type == ARGUMENT_LITERAL) {
        take_literal(parser);
        return;
    }
    parser->word = Decode_Keep(String_ExtractSS(scanner.text, parser->start, scanner.length));
    scanner.offset = scanner.length;
}

/* ---- Keywords ---- */

/* The name of a keyword has been read. Makes the word its value, or NIL if there is none: after it
   comes another name, or it has as many values as it can. */
static void take_value(struct parser *parser)
{
    const struct keyword *keyword = Decode_Keyword(parser->keyword);

    Decode_DisposeString(&parser->word);
    Decode_SkipSpace();
    uint32_t offset = scanner.offset;
    if (Decode_NextIsName() || keyword->next_index >= keyword->most_quantity) {
        scanner.offset = offset;
        return;
    }
    (void)Decode_ReadWord(false, ", ", &parser->word);
}

/* The word came after a '-'. If it names a keyword, makes that the one for the next value, and the
   word its value. If not, returns false, perhaps with an error. When the keyword before it takes
   text, though, the word is only part of that.
   FAULT: after "-noname", the copy of the word isn't given back. Acorn: 0F567 */
static bool take_keyword(struct parser *parser)
{
    result_t error = 0;

    if (scanner.quoted) {
        return false;
    }
    /* Nothing changes the copy. 0.12 made capitals of it. */
    address_t copy = Decode_Keep(String_CopySS(Decode_Text(parser->word)));
    if (copy == NIL) {
        return false;
    }
    bool found = find(parser, Decode_Text(copy), true, &parser->keyword, &error);
    if (found) {
        parser->start = scanner.offset;
    }
    if (takes_text(parser->keyword)) {
        Decode_DisposeString(&copy);
        take_text(parser, Decode_Keyword(parser->keyword)->type);
        return true;
    }
    if (found && Decode_Keyword(parser->keyword)->state == 0) {
        Decode_Keyword(parser->keyword)->next_index = 0;
        Decode_DisposeString(&parser->word);
        return true;
    }
    if (found) {
        take_value(parser);
    }
    Decode_DisposeString(&copy);
    if (!found) {
        scanner.error = error;
    }
    return found;
}

/* ---- The whole text ---- */

/* Reads one value, and the name of its keyword if it has one. */
static void read_item(struct parser *parser, bool after_comma)
{
    Decode_SkipSpace();
    if (Decode_NextIsName()) {
        if (!Decode_ReadWord(false, ", ", &parser->word) || !take_keyword(parser)) {
            Decode_SetErrorWithString(DECODE_NOT_A_KEYWORD, parser->word);
        } else if (after_comma) {
            Decode_SetError(DECODE_NOTHING_AFTER_COMMA);
        }
    } else if (takes_text(parser->keyword)) {
        take_text(parser, Decode_Keyword(parser->keyword)->type);
    } else {
        (void)Decode_ReadWord(false, ", ", &parser->word);
    }
}

/* Gives the word to a keyword. */
static void add_word(struct parser *parser, address_t keyword)
{
    if (Decode_Ok() && parser->word != NIL) {
        Decode_AddFromString(Decode_Keyword(keyword), &parser->word);
    }
}

/* Takes a comma, and returns true if there was one. Then the next value is for the same keyword.
   If not, it is for the one after. */
static bool take_comma(struct parser *parser)
{
    const struct keyword *keyword = Decode_Keyword(parser->keyword);
    char c;

    Decode_SkipSpace();
    if (Decode_Next(&c) && c == ',') {
        return true;
    }
    if (keyword->only_by_name == 0) {
        parser->next = keyword->next;
        skip_named(&parser->next);
    }
    Decode_Back();
    return false;
}

/* Checks that every keyword has enough values. Acorn: 0F6C9 */
static void check_quantities(address_t keywords)
{
    for (address_t i = keywords; i != NIL; i = Decode_Keyword(i)->next) {
        struct keyword *keyword = Decode_Keyword(i);

        if (keyword->present != 0 && keyword->state == 0) {
            keyword->quantity = 0;
        }
        if (keyword->quantity < keyword->least_quantity) {
            Decode_SetErrorWithString(DECODE_VALUE_NEEDED, keyword->names);
        }
        if (keyword->exact != 0 && keyword->quantity < keyword->most_quantity) {
            Decode_SetErrorWithString(DECODE_TOO_FEW_VALUES, keyword->names);
        }
    }
}

/* Reads what the user typed. Returns false after an error.
   FAULT: for a comma at the end, the error should be DECODE_NOTHING_AFTER_COMMA. The one there is
   needs a word, and there is none. Acorn: 0F70E */
bool Decode_ParseText(address_t keywords, const char *text, uint32_t count)
{
    struct parser parser = {
        .keywords = keywords,
        .keyword = NIL,
        .next = keywords,
        .word = NIL,
    };
    bool after_comma = false;
    char c;

    scanner.facility = FACILITY_PARAMETER;
    Decode_Select(text, count);
    skip_named(&parser.next);
    while (Decode_Peek(&c)) {
        if (!after_comma) {
            parser.keyword = parser.next;
        }
        read_item(&parser, after_comma);
        if (parser.keyword == NIL) {
            Decode_SetErrorWithString(DECODE_NO_KEYWORD_FOR, parser.word);
            return false;
        }
        add_word(&parser, parser.keyword);
        Decode_DisposeString(&parser.word);
        parser.start = scanner.offset;
        after_comma = take_comma(&parser);
        Decode_SkipSpace();
    }
    if (after_comma) {
        Decode_SetErrorWithString(DECODE_NO_KEYWORD_FOR, NIL);
    }
    if (parser.next != NIL && Decode_Keyword(parser.next)->type == ARGUMENT_REST &&
        scanner.offset != parser.start) {
        take_text(&parser, ARGUMENT_REST); /* only the spaces at the end */
        add_word(&parser, parser.next);
    }
    check_quantities(keywords);
    return Decode_Ok();
}
