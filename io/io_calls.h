/* The calls to the BBC Micro's operating system, as panos/machine.h describes them. */
#ifndef IO_CALLS_H
#define IO_CALLS_H

#include "io_processor.h"

result_t io_byte(uint32_t a, uint32_t *x, uint32_t *y, uint32_t *carry); /* io_byte.c */
result_t io_word(uint32_t a, uint8_t *block);                            /* io_word.c */

#endif
