/* DecodeArg: reading a program's key string. From Panos 1.40, module 35 (0EC8C to 0EEEB, and 0F256
   to 0F40D). decode_arg.h says what is in one. */
#include "decode_private.h"

/* The options, in the order of the letters below. The last is for all the ways to give a quantity.
 */
enum option {
    OPTION_ALWAYS,
    OPTION_KEYWORD,
    OPTION_PRESENCE,
    OPTION_NO,
    OPTION_STATE,
    OPTION_INTEGER,
    OPTION_CARDINAL,
    OPTION_BOOLEAN,
    OPTION_FILE,
    OPTION_LITERAL,
    OPTION_REST,
    OPTION_QUANTITY,
};

static const char option_letters[] = "AKPNSICBELR";
static const char name_endings[] = "/, [";

enum {
    MOST_QUANTITY = 10000,
};

/* ---- Quantities ---- */

/* Turns a string into a number. A wrong one is an error. Acorn: 0E9AD */
static uint32_t take_number(address_t string)
{
    const char *text = Decode_Text(string);
    uint32_t count = String_LengthS(text);
    uint32_t number = 0;
    result_t result = Convert_StringToCardinal(&number, text, count);

    if (result < 0 && Decode_Ok()) {
        scanner.error = Error_SetErrorInformation(result, text, count);
    }
    return number;
}

/* Reads a quantity, such as "3" or "=3". The '=' has been taken.
   FAULT: the string with the number isn't given back.
   FAULT: this should also find "/R/3", which can't have more than one value. It looks at the type,
   but that isn't set until all the options have been read. */
static void read_quantity(struct keyword *keyword)
{
    address_t string;
    uint32_t number = 0;

    if (Decode_ReadWord(false, name_endings, &string)) {
        number = take_number(string);
    } else {
        Decode_SetError(DECODE_BAD_QUANTITY);
    }
    if (!Decode_Ok()) {
        number = 1;
    }
    if (number > MOST_QUANTITY) {
        Decode_SetError(DECODE_LARGE_QUANTITY);
        number = 1;
    }
    keyword->most_quantity = number;
    Decode_Back();
}

/* ---- Options ---- */

/* Reads the rest of an option that begins with this character. Returns false after an error.
   Acorn: 0ECAD */
static bool read_option(char c, enum option *option, struct keyword *keyword)
{
    uint32_t index = 0;

    if (String_FindC(option_letters, sizeof option_letters - 1, c, &index)) {
        *option = (enum option)index;
        return Decode_Ok();
    }
    *option = OPTION_QUANTITY;
    if (c == '?') {
        keyword->most_quantity = MOST_QUANTITY;
    } else if (c == '=') {
        keyword->exact = true;
        if (!Decode_Next(&c)) {
            Decode_SetError(DECODE_BAD_QUANTITY);
        }
        Decode_Back();
        read_quantity(keyword);
    } else if (c >= '0' && c <= '9') {
        Decode_Back();
        read_quantity(keyword);
    } else {
        Decode_SetError(DECODE_NO_OPTION);
    }
    return Decode_Ok();
}

static bool is_type(enum option option)
{
    return option >= OPTION_INTEGER && option <= OPTION_REST;
}

/* Reads all the options of a keyword. Returns a bit for each. */
static uint32_t read_options(struct keyword *keyword)
{
    uint32_t options = 0;
    bool has_type = false;
    enum option option = OPTION_ALWAYS;
    char c;

    while (Decode_Ok() && Decode_Next(&c) && c == '/') {
        if (!Decode_Next(&c)) {
            Decode_SetError(DECODE_NO_OPTION);
            continue;
        }
        if (c >= 'a' && c <= 'z') {
            c = (char)(c - 'a' + 'A');
        }
        if (!read_option(c, &option, keyword)) {
            continue;
        }
        if ((options >> option & 1) != 0) {
            Decode_SetError(DECODE_OPTION_TWICE);
            continue;
        }
        options |= 1u << option;
        if (is_type(option) && has_type) {
            Decode_SetError(DECODE_TWO_TYPES);
        }
        has_type = has_type || is_type(option);
    }
    Decode_Back();
    return options;
}

/* Sets the type that goes with some options. A keyword that can't have a value, such as one with
   "/0", is a state. */
static void set_type(struct keyword *keyword, uint32_t options)
{
    static const enum argument_type types[] = {
        ARGUMENT_INTEGER, ARGUMENT_CARDINAL, ARGUMENT_BOOLEAN,
        ARGUMENT_FILE,    ARGUMENT_LITERAL,  ARGUMENT_REST,
    };

    uint32_t i = 0;

    if (keyword->most_quantity == 0) {
        keyword->type = ARGUMENT_STATE;
        return;
    }
    while (i < sizeof types / sizeof *types && (options >> (OPTION_INTEGER + i) & 1) == 0) {
        i++;
    }
    if (i < sizeof types / sizeof *types) {
        keyword->type = types[i];
    }
}

/* Reads the options of a keyword, and an extension. Returns false after an error. Acorn: 0ED82 */
static bool parse_options(struct keyword *keyword)
{
    uint32_t options = read_options(keyword);
    char c;

    /* A state can have "no", and so on: each of these four has the ones before it. */
    if ((options >> OPTION_STATE & 1) != 0) {
        options |= 1u << OPTION_NO;
        keyword->most_quantity = 0;
        keyword->exact = true;
    }
    if ((options >> OPTION_NO & 1) != 0) {
        options |= 1u << OPTION_PRESENCE;
    }
    if ((options >> OPTION_PRESENCE & 1) != 0) {
        options |= 1u << OPTION_KEYWORD;
    }
    keyword->only_by_name = options >> OPTION_KEYWORD & 1;
    keyword->presence_matters = options >> OPTION_PRESENCE & 1;
    keyword->can_have_no = options >> OPTION_NO & 1;
    if ((options >> OPTION_ALWAYS & 1) != 0) {
        keyword->least_quantity = 1;
    }
    set_type(keyword, options);
    if (keyword->type == ARGUMENT_FILE && Decode_Peek(&c) && c == '-') {
        (void)Decode_ReadWord(false, name_endings, &keyword->extension);
    }
    return Decode_Ok();
}

/* ---- Keywords ---- */

/* Reads the default values, if there are any. The first value that the user gives will replace the
   first of them, and any that it doesn't replace stay. Acorn: 0F256 */
static bool parse_defaults(struct keyword *keyword)
{
    address_t string;
    char c;

    if (!Decode_Next(&c) || c != '[') {
        Decode_Back();
        return Decode_Ok();
    }
    if (keyword->exact) {
        Decode_SetError(DECODE_DEFAULT_WITH_EXACT);
        return false;
    }
    do {
        Decode_SkipSpace();
        if (Decode_ReadWord(false, ", ]", &string)) {
            Decode_AddFromString(keyword, &string);
        }
        Decode_DisposeString(&string);
    } while (Decode_Ok() && Decode_Next(&c) && c != ']');
    if (c != ']') {
        Decode_SetError(DECODE_NO_BRACKET);
    }
    keyword->next_index = 0;
    return Decode_Ok();
}

/* Reads a keyword. If something is wrong, only its values are given back.
   FAULT: its names, and its values if it was the options that were wrong, are lost. */
static bool parse_keyword(struct keyword *keyword)
{
    if (!Decode_ReadWord(false, name_endings, &keyword->names)) { /* Acorn: 0EC8C */
        Decode_SetError(DECODE_NO_NAME);
    }
    if (!Decode_Ok() || !parse_options(keyword)) {
        return false;
    }
    if (!parse_defaults(keyword)) {
        Decode_RemoveValues(keyword);
        return false;
    }
    return true;
}

/* Copies a keyword to the heap, at the end of a list. Acorn: 0F2F9, 0F2D7 */
static void add_keyword(address_t *list, const struct keyword *keyword)
{
    address_t new;

    Decode_New(&new, sizeof *keyword);
    if (!Decode_Ok()) {
        return;
    }
    *Decode_Keyword(new) = *keyword;
    while (*list != NIL) {
        list = &Decode_Keyword(*list)->next;
    }
    *list = new;
}

/* Takes what is between two keywords. The first character of it must be a comma or a space. */
static void take_delimiter(char *c)
{
    if (Decode_Next(c) && *c != ',' && !Decode_IsSpace(*c)) {
        Decode_SetError(DECODE_NO_DELIMITER);
    }
    while (Decode_Next(c) && (*c == ',' || Decode_IsSpace(*c))) {
    }
    Decode_Back();
}

/* Reads a whole key string. Returns false after an error. Acorn: 0F325 */
bool Decode_ParseKeys(address_t arguments, const char *keys, uint32_t count)
{
    static const struct keyword empty = {
        .next = NIL,
        .names = NIL,
        .type = ARGUMENT_STRING,
        .values = NIL,
        .files = NIL,
        .extension = NIL,
        .most_quantity = 1,
    };
    struct decoded *decoded = AT(arguments);
    char c;

    scanner.facility = FACILITY_KEY_STRING;
    Decode_Select(keys, count);
    Decode_SkipSpace();
    do {
        struct keyword keyword = empty;

        if (parse_keyword(&keyword)) {
            add_keyword(&decoded->keywords, &keyword);
        }
        take_delimiter(&c);
    } while (c != 0 && Decode_Ok());
    return Decode_Ok();
}
