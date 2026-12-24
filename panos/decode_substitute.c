/* DecodeArg: putting the values of arguments in a line of text. From Panos 1.40, module 35 (0FB22
   to 10072).

   In the text "<name>" stands for the values of an argument, or for a global string. "<-name>" is
   for files, without their extensions. */
#include "decode_private.h"

/* The work so far. */
struct substitution {
    address_t text;                  /* the result */
    uint32_t length;                 /* of that */
    uint32_t most;                   /* how long it can be */
    uint32_t copied;                 /* how much of the line has been dealt with */
    uint32_t word;                   /* where the word that is being looked at begins */
    char buffer[DECODE_BUFFER_SIZE]; /* what to add next */
};

/* ---- Adding to the result ---- */

/* Adds the part of the line that is before the word, without its '\'s. */
static void add_line(struct substitution *s)
{
    address_t part = Decode_Keep(String_New(s->word - s->copied));
    uint32_t offset = scanner.offset;
    uint32_t length = 0;
    char c;

    scanner.offset = s->copied;
    while (scanner.offset < s->word && Decode_NextEscaped(&c)) {
        ((char *)AT(part))[length] = c;
        length++;
    }
    scanner.escaped = false;
    if (length < s->word - s->copied) {
        address_t shorter = Decode_Keep(String_ExtractSS(Decode_Text(part), 0, length));

        Decode_Dispose(&part);
        part = shorter;
    }
    scanner.offset = offset;
    s->length += length;
    address_t joined = Decode_Keep(String_ConcatSS(Decode_Text(s->text), Decode_Text(part)));
    Decode_DisposeString(&part);
    Decode_DisposeString(&s->text);
    s->text = joined;
}

/* Adds the part of the line before the word, and then what is in the buffer. Acorn: 0FB83 */
static void add(struct substitution *s)
{
    if (s->copied < s->word) {
        add_line(s);
    }
    if (s->buffer[0] != 0) {
        s->length += String_LengthC(s->buffer, sizeof s->buffer);
        address_t joined =
            Decode_Keep(String_ConcatSC(Decode_Text(s->text), s->buffer, sizeof s->buffer));

        Decode_DisposeString(&s->text);
        s->text = joined;
    }
    if (s->length > s->most) {
        scanner.error = PANOS_BUFFER_ERROR(FACILITY_PARAMETER);
    }
}

/* Adds what is in the buffer in place of the word. */
static void add_in_place(struct substitution *s)
{
    add(s);
    s->copied = scanner.offset;
}

/* ---- Values ---- */

/* Adds the name of a keyword, as the user could give it: "-name", or "-Noname". There is a space
   after it if there will be values. */
static void add_name(struct substitution *s, const struct keyword *keyword)
{
    const char *start = keyword->state != 0 ? "-" : "-No";
    uint32_t end = 0;

    String_ConcatCC(start, ANY_COUNT, Decode_Text(keyword->names), ANY_COUNT, s->buffer,
                    sizeof s->buffer);
    if (String_FindC(s->buffer, sizeof s->buffer, '=', &end)) {
        s->buffer[end] = 0;
    }
    if (keyword->quantity != 0 && keyword->type != ARGUMENT_STATE) {
        end = String_LengthC(s->buffer, sizeof s->buffer);
        s->buffer[end] = ' ';
        s->buffer[end + 1] = 0;
    }
    add_in_place(s);
}

/* Puts the name of a file in the buffer, perhaps without its extension. */
static void put_file(struct substitution *s, const char *name, bool without_extension)
{
    uint32_t end = 0;

    if (without_extension && String_FindS(name, '-', &end)) {
        String_ExtractCC(name, ANY_COUNT, 0, end, s->buffer, sizeof s->buffer);
    } else {
        String_CopySC(name, s->buffer, sizeof s->buffer);
    }
}

/* Puts a value in the buffer, as text. */
static void put_value(struct substitution *s, uint32_t type, uint32_t content,
                      bool without_extension)
{
    uint32_t length;

    switch (type) {
    case ARGUMENT_INTEGER:
        (void)Convert_IntegerToString(s->buffer, sizeof s->buffer, &length, (int32_t)content, 10);
        break;
    case ARGUMENT_CARDINAL:
        (void)Convert_CardinalToString(s->buffer, sizeof s->buffer, &length, content, 10);
        break;
    case ARGUMENT_BOOLEAN:
        (void)Convert_BooleanToString(s->buffer, sizeof s->buffer, &length, content);
        break;
    case ARGUMENT_FILE:
        put_file(s, Decode_Text(content), without_extension);
        break;
    default:
        String_CopySC(Decode_Text(content), s->buffer, sizeof s->buffer);
        break;
    }
}

/* Puts what goes between two values after the one in the buffer, as far as it fits. */
static void put_separator(struct substitution *s, uint32_t type)
{
    const char *separator = type == ARGUMENT_LITERAL ? " " : ", ";
    uint32_t end = String_LengthC(s->buffer, sizeof s->buffer);

    for (; *separator && end < sizeof s->buffer; separator++) {
        s->buffer[end] = *separator;
        end++;
    }
    if (end < sizeof s->buffer) {
        s->buffer[end] = 0;
    }
}

/* Adds the values of a keyword, and its name if it has option P. One that is wrong is an error, and
   ends that. Acorn: 0FC55 */
static void add_keyword(struct substitution *s, const struct keyword *keyword,
                        bool without_extension)
{
    const struct value *values = AT(keyword->values);

    if (keyword->presence_matters != 0 && keyword->present != 0) {
        add_name(s, keyword);
    }
    if (keyword->quantity == 0 || keyword->type == ARGUMENT_STATE ||
        (keyword->presence_matters != 0 && keyword->present == 0)) {
        s->buffer[0] = 0;
        add_in_place(s);
        return;
    }
    for (uint32_t i = 0; i < keyword->quantity; i++) {
        if (values[i].error < 0) {
            scanner.error = Error_SetErrorInformation(values[i].error,
                                                      Decode_Text(values[i].content), ANY_COUNT);
            return;
        }
        put_value(s, keyword->type, values[i].content, without_extension);
        if (i + 1 < keyword->quantity) {
            put_separator(s, keyword->type);
        }
        add_in_place(s);
    }
}

/* ---- The line ---- */

/* Gets the name from what was in "<>", and whether there is a '-' in front. It ends at a space.
   Acorn: 0FB22 */
static bool get_name(const char *word, char *name)
{
    uint32_t start = 0;
    bool minus;

    while (word[start] == ' ') {
        start++;
    }
    minus = word[start] == '-';
    start += minus ? 1 : 0;
    uint32_t end = start;
    if (String_FindS(word, ' ', &end) || start > 0) {
        String_ExtractCC(word, ANY_COUNT, start, end, name, DECODE_NAME_COUNT);
    } else {
        String_CopySC(word, name, DECODE_NAME_COUNT);
    }
    return minus;
}

/* Adds what a name in "<>" stands for. */
static void substitute(struct substitution *s, const char *word, address_t arguments)
{
    char name[DECODE_NAME_COUNT + 2] = ""; /* String_ExtractCC can go one past the end */
    address_t keyword = NIL;
    uint32_t length;
    bool minus = get_name(word, name);

    if (Decode_IsValid(arguments) &&
        Decode_FindArgument(arguments, name, DECODE_NAME_COUNT, ALL_TYPES, &keyword) >= 0) {
        if (minus && Decode_Keyword(keyword)->type != ARGUMENT_FILE) {
            scanner.error = Decode_KeyError(DECODE_MINUS_NEEDS_FILE, "", 1);
        }
        add_keyword(s, Decode_Keyword(keyword), minus);
    } else if (!minus && GlobalString_GetGlobalString(s->buffer, sizeof s->buffer, &length, name,
                                                      DECODE_NAME_COUNT) >= 0) {
        add(s);
    } else {
        scanner.error = Decode_UserError(DECODE_NO_SUBSTITUTE, name, DECODE_NAME_COUNT);
    }
    s->copied = scanner.offset;
}

/* Reads a word of the line, and deals with it if it is in "<>". The '>' hasn't been taken yet. */
static void read_part(struct substitution *s, address_t arguments)
{
    address_t word;
    char c;

    Decode_SkipSpace();
    s->word = scanner.offset;
    bool in_brackets = Decode_Peek(&c) && c == '<';
    if (Decode_ReadWord(true, ", <", &word) && in_brackets) {
        Decode_SkipSpace();
        if (Decode_Next(&c) && c == '>') {
            substitute(s, Decode_Text(word), arguments);
        } else {
            scanner.error = Decode_UserError(DECODE_NO_ANGLE_BRACKET, "", 1);
        }
    }
    Decode_DisposeString(&word);
}

/* A quote that isn't closed is no error here: it is only an apostrophe. */
static void forgive_quotes(void)
{
    const uint32_t code_bits = 0xFFFFF;

    if (scanner.error < 0 && ((uint32_t)scanner.error & code_bits) ==
                                 ((uint32_t)Decode_UserError(DECODE_NO_QUOTE, "", 1) & code_bits)) {
        scanner.error = 0;
    }
}

/* The arguments can be NIL. Then there are only global strings. Acorn: 105EE, 0FEA2 */
result_t DecodeArg_Substitute(char *result, uint32_t result_count, uint32_t *length,
                              const char *text, uint32_t count, address_t arguments)
{
    struct substitution s = {
        .text = Decode_Keep(String_CopyCS("", 1)),
        .most = result_count,
    };
    char c;

    scanner.error = 0;
    scanner.facility = FACILITY_PARAMETER;
    Decode_Select(text, count);
    do {
        s.buffer[0] = 0;
        read_part(&s, arguments);
        Decode_SkipSpace();
        if (Decode_Next(&c) && c != ',' && !Decode_IsSpace(c)) {
            Decode_Back();
        }
    } while (c != 0 && Decode_Ok());
    forgive_quotes();
    if (Decode_Ok()) {
        s.word = scanner.offset;
        s.buffer[0] = 0;
        add(&s);
        scanner.error = Decode_GiveText(s.text, result, result_count, length);
    }
    Decode_DisposeString(&s.text);
    return scanner.error;
}
