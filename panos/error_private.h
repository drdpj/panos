/* What the files of Error share. */
#ifndef ERROR_PRIVATE_H
#define ERROR_PRIVATE_H

#include "machine.h"

/* Codes of Error itself. The names are ours. */
enum {
    ERROR_NOT_AN_ERROR = 0,
    ERROR_NO_INFORMATION = 1,
};

/* error.c */
result_t Error_FindInformation(result_t error, const char **text);

/* error_text.c */
const uint8_t *Error_FindText(uint32_t facility, uint32_t code);

#endif
