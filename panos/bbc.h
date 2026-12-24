/* BBC: the BBC Micro's own calls, for programs. The names of the procedures are Acorn's. */
#ifndef BBC_H
#define BBC_H

#include "panos.h"

/* OS_BYTE number a. X and Y are returned as bytes, and the carry as 0 or 1. */
result_t BBC_OSByte(uint32_t *x_after, uint32_t *y_after, uint32_t *carry, uint32_t a, uint32_t x,
                    uint32_t y);
/* OS_WORD number a, with its block. */
result_t BBC_OSWord(uint32_t a, uint8_t *block);

/* A program can have a file loaded into the I/O processor's memory, or saved from there, with an
   address above those of the 32016. This changes such an address to one that File can use. If there
   isn't that much memory there, it is an error, about the file with this name. The name is ours. */
result_t BBC_FindAddress(address_t *address, uint32_t length, const char *name, uint32_t count);

/* What OS_FILE is given, and gives back. */
struct osfile_block {
    uint32_t load;
    uint32_t execute;
    uint32_t start; /* or the length of the file */
    uint32_t end;   /* or its attributes */
};

result_t BBC_OSFile(uint32_t action, const char *name, uint32_t count, struct osfile_block *block);

/* The same, but an error is signalled and not returned. The first returns the carry. */
uint32_t BBC_XOSByte(uint32_t *x_after, uint32_t *y_after, uint32_t a, uint32_t x, uint32_t y);
void BBC_XOSWord(uint32_t a, uint8_t *block);
uint32_t BBC_XOSFile(uint32_t action, const char *name, uint32_t count, struct osfile_block *block);

#endif
