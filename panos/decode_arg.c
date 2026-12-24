/* DecodeArg: working out the arguments of a program. From Panos 1.40, module 35 (0E644 to 106FE).

   This file has the start and the end of it. The others are:
     decode_scan.c        reads characters and words
     decode_store.c       strings and records
     decode_find.c        finds a keyword by its name
     decode_keys.c        reads the program's key string
     decode_text.c        reads what the user typed
     decode_values.c      keeps the values
     decode_help.c        looks for -help and -identify after an error
     decode_get.c         gives the values to the program
     decode_substitute.c  puts values in a line of text
     decode_signal.c      the X procedures (module 41)
     argument_init.c      the arguments that every program has */
#include "decode_private.h"

/* These have three zero bytes at the end, to fill struct decoded. */
static const char valid_password[8] = "Keith";
static const char old_password[8] = "David";

static void set_password(struct decoded *decoded, const char *password)
{
    for (uint32_t i = 0; i < sizeof decoded->password; i++) {
        decoded->password[i] = password[i];
    }
}

/* Counts the values that are wrong. Acorn: 0FA38 */
static result_t count_wrong(address_t keywords)
{
    result_t wrong = 0;

    for (address_t i = keywords; i != NIL; i = Decode_Keyword(i)->next) {
        const struct value *values = AT(Decode_Keyword(i)->values);

        for (uint32_t j = 0; j < Decode_Keyword(i)->quantity; j++) {
            wrong += values[j].error < 0 ? 1 : 0;
        }
    }
    return wrong;
}

/* Makes the record that DecodeInit returns, without any keywords. */
static bool make_decoded(address_t *address)
{
    Decode_New(address, sizeof(struct decoded));
    if (!Decode_Ok()) {
        return false;
    }
    struct decoded *decoded = AT(*address);
    set_password(decoded, valid_password);
    decoded->keywords = NIL;
    return true;
}

/* If there is an error, *arguments stays as it was. Acorn: 10073, 0FA73 */
result_t DecodeArg_DecodeInit(address_t *arguments, const char *keys, uint32_t key_count,
                              const char *text, uint32_t text_count)
{
    address_t address;

    scanner.error = 0;
    scanner.facility = FACILITY_KEY_STRING;
    if (make_decoded(&address) && Decode_ParseKeys(address, keys, key_count)) {
        const struct decoded *decoded = AT(address);

        if (Decode_ParseText(decoded->keywords, text, text_count)) {
            *arguments = address;
            return count_wrong(decoded->keywords);
        }
        Decode_LookForHelp(decoded->keywords, text, text_count);
    }
    result_t error = scanner.error;
    (void)DecodeArg_DecodeEnd(address);
    return error;
}

/* Gives back what DecodeInit made.
   FAULT: the extensions of files aren't given back. Acorn: 1060B, 0FAD0 */
result_t DecodeArg_DecodeEnd(address_t arguments)
{
    if (!Decode_IsValid(arguments)) {
        return Decode_KeyError(DECODE_BAD_INFORMATION, "", 1);
    }
    struct decoded *decoded = AT(arguments);
    address_t i = decoded->keywords;
    while (i != NIL) {
        address_t next = Decode_Keyword(i)->next;

        Decode_DisposeString(&Decode_Keyword(i)->names);
        Decode_RemoveValues(Decode_Keyword(i));
        Decode_Dispose(&i);
        i = next;
    }
    set_password(decoded, old_password);
    Decode_Dispose(&arguments);
    return 0;
}
