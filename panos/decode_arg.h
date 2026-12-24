/* DecodeArg: working out the arguments of a program. The names of the procedures are Acorn's.

   A program says what arguments it takes with a key string, such as

     Source/A/E-mod Object/K/E-obj Lines/C[66] LISt/S Options/L

   The user can give them by name, "-source prog", or by place, "prog". A small letter in a name
   can be left out, with those after it: "LISt" is also "-lis". "Verbose=Verbosity" is two names
   for one argument. After a '/' come options:
     A  it must be given
     K  it can be given only by name
     P  the program can ask whether its name was given. It has K too
     N  its name can have "no" in front. It has P too
     S  a state: it has no value, only its name. It has N too
     I, C, B  an integer, a cardinal, or true or false
     E  a file that is there, or a pattern for several. "-mod" after it is the extension it gets
     L  all the text up to the next name
     R  all the text up to the end
     3, ?, =3  it can have up to 3 values, any number, or must have 3
   The defaults are in square brackets. */
#ifndef DECODE_ARG_H
#define DECODE_ARG_H

#include "file.h"

/* Works out the arguments. Sets *arguments, which the procedures below want, and which
   DecodeArg_DecodeEnd gives back. Returns how many values were wrong, such as a file that isn't
   there. To ask for one of those gives its error. (decode_arg.c) */
result_t DecodeArg_DecodeInit(address_t *arguments, const char *keys, uint32_t key_count,
                              const char *text, uint32_t text_count);
result_t DecodeArg_DecodeEnd(address_t arguments);

/* The same for the arguments of the program that is running, with the ones that every program has:
   -help, -identify, -error and so on. This obeys those. (argument_init.c) */
result_t DecodeArg_ArgumentInit(address_t *arguments, const char *keys, uint32_t key_count,
                                bool with_input, bool with_output, const char *identity,
                                uint32_t identity_count, address_t help);

/* Get a value. The first has index 1. (decode_get.c) */
result_t DecodeArg_GetStringArg(char *value, uint32_t value_count, uint32_t *length,
                                const char *name, uint32_t count, uint32_t index,
                                address_t arguments);
result_t DecodeArg_GetFileArg(char *value, uint32_t value_count, uint32_t *length,
                              struct directory_information *information, const char *name,
                              uint32_t count, uint32_t index, address_t arguments);
result_t DecodeArg_GetIntegerArg(int32_t *value, const char *name, uint32_t count, uint32_t index,
                                 address_t arguments);
result_t DecodeArg_GetCardinalArg(uint32_t *value, const char *name, uint32_t count, uint32_t index,
                                  address_t arguments);
result_t DecodeArg_GetBooleanArg(uint32_t *value, const char *name, uint32_t count, uint32_t index,
                                 address_t arguments);

/* Was the name given, and was it without "no"? How many values are there? (decode_get.c) */
result_t DecodeArg_GetPresence(uint32_t *present, const char *name, uint32_t count,
                               address_t arguments);
result_t DecodeArg_GetStateArg(uint32_t *state, const char *name, uint32_t count,
                               address_t arguments);
result_t DecodeArg_GetNumberOfValues(uint32_t *number, const char *name, uint32_t count,
                                     address_t arguments);

/* Copies a line of text, with the values of arguments in place of their names in "<name>".
   (decode_substitute.c) */
result_t DecodeArg_Substitute(char *result, uint32_t result_count, uint32_t *length,
                              const char *text, uint32_t count, address_t arguments);

/* The same, but an error is signalled and not returned. (decode_signal.c) */
address_t DecodeArg_XDecodeInit(const char *keys, uint32_t key_count, const char *text,
                                uint32_t text_count);
address_t DecodeArg_XArgumentInit(const char *keys, uint32_t key_count, bool with_input,
                                  bool with_output, const char *identity, uint32_t identity_count,
                                  address_t help);
uint32_t DecodeArg_XGetStateArg(const char *name, uint32_t count, address_t arguments);
uint32_t DecodeArg_XGetPresence(const char *name, uint32_t count, address_t arguments);
uint32_t DecodeArg_XGetStringArg(char *value, uint32_t value_count, const char *name,
                                 uint32_t count, uint32_t index, address_t arguments);
uint32_t DecodeArg_XGetFileArg(char *value, uint32_t value_count,
                               struct directory_information *information, const char *name,
                               uint32_t count, uint32_t index, address_t arguments);
uint32_t DecodeArg_XGetBooleanArg(const char *name, uint32_t count, uint32_t index,
                                  address_t arguments);
int32_t DecodeArg_XGetIntegerArg(const char *name, uint32_t count, uint32_t index,
                                 address_t arguments);
uint32_t DecodeArg_XGetCardinalArg(const char *name, uint32_t count, uint32_t index,
                                   address_t arguments);
uint32_t DecodeArg_XGetNumberOfValues(const char *name, uint32_t count, address_t arguments);
uint32_t DecodeArg_XSubstitute(char *result, uint32_t result_count, const char *text,
                               uint32_t count, address_t arguments);
void DecodeArg_XDecodeEnd(address_t arguments);

#endif
