/* DecodeArg: looking for -help and -identify after an error. From Panos 1.40, module 35 (0F8AD to
   0FA37). Someone who asks for help shouldn't have to get the other arguments right. */
#include "decode_private.h"

enum {
    MOST_KEPT = 5, /* how many errors have information. error.c explains this */
};

/* Finds a keyword of the program's by its whole name or a short one. */
static address_t keyword_named(const char *name, address_t keywords)
{
    address_t copy = Decode_Keep(String_CopyCS(name, ANY_COUNT));
    address_t keyword = NIL;
    result_t error;

    if (!Decode_FindKeyword(Decode_Text(copy), keywords, &keyword, &error)) {
        keyword = NIL;
    }
    Decode_DisposeString(&copy);
    return keyword;
}

/* Reads the next word, with or without a '-', and a comma after it. Returns the keyword that it
   names, or NIL. Sets *more to false at the end of the text. */
static address_t next_keyword(address_t keywords, bool *more)
{
    address_t keyword = NIL;
    address_t word;
    result_t error;
    char c;

    Decode_SkipSpace();
    if (Decode_Next(&c) && c != '-') {
        Decode_Back();
    }
    if (Decode_ReadWord(false, ", ", &word)) {
        (void)Decode_FindKeyword(Decode_Text(word), keywords, &keyword, &error);
        Decode_DisposeString(&word);
    }
    Decode_SkipSpace();
    if (Decode_Next(&c) && c == ',') {
        Decode_SkipSpace();
    } else {
        Decode_Back();
    }
    *more = c != 0;
    return keyword;
}

/* Looks in the whole text for names of the two keywords. Returns the error that says which there
   were, or 0. */
static result_t look(address_t keywords, const char *text, uint32_t count)
{
    address_t help = keyword_named("HELP", keywords);
    address_t identify = keyword_named("IDENTIFY", keywords);
    bool wants_help = false;
    bool wants_identify = false;
    bool more = help != NIL || identify != NIL;

    Decode_Select(text, count);
    while (more) {
        address_t keyword = next_keyword(keywords, &more);

        if (keyword != NIL && keyword == help) {
            wants_help = true;
        } else if (keyword != NIL && keyword == identify) {
            wants_identify = true;
        }
    }
    if (wants_help) {
        return Decode_UserError(wants_identify ? DECODE_HELP_AND_IDENTIFY : DECODE_HELP, "", 1);
    }
    return wants_identify ? Decode_UserError(DECODE_IDENTIFY, "", 1) : 0;
}

/* There was an error in what the user typed. If they wanted help, or to know which version of the
   program this is, changes the error to one that says so.

   Looking makes errors of its own, which would replace the information of the first one. So that is
   kept here, and put back. Acorn: 0F8AD */
void Decode_LookForHelp(address_t keywords, const char *text, uint32_t count)
{
    char information[DECODE_BUFFER_SIZE];
    uint32_t length;
    result_t error = scanner.error;
    uint32_t index = (uint32_t)error >> 28 & 7;
    bool has_information = index >= 1 && index <= MOST_KEPT;

    if (has_information) {
        has_information =
            Error_GetErrorInformation(information, sizeof information, &length, error) >= 0;
    }
    scanner.error = 0;
    scanner.error = look(keywords, text, count);
    if (!Decode_Ok()) {
        return;
    }
    scanner.error =
        has_information ? Error_SetErrorInformation(error, information, sizeof information) : error;
}
